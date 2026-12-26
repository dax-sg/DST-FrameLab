"""Coordinator for a local Master/Caves pair. The CLI never launches DST.

Inputs are milestone seconds relative to each shard's own process creation.
The output is a target start-to-start interval, not extra time on top of it.
Only use a measured profile from the same host, save and launch arrangement.
"""
import argparse
import json
import math
import re
import statistics
import time
from pathlib import Path

def seconds(value):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError("expected numeric time")
    if not math.isfinite(value) or not 0 <= value <= 86400:
        raise ValueError("expected finite non-negative time")
    return float(value)

def analyze(phases):
    rows = []
    waits = []
    for name, record in phases.items():
        ground, cave = record["Master"], record["Caves"]
        spacing = seconds(record.get("timing",{}).get("actual",0.0))
        listen = seconds(ground["listen"][0])
        dial = list(map(seconds, cave["dial"]))
        retry = list(map(seconds, cave.get("retry", [])))
        if not dial or len(dial) != len(retry)+1:
            raise ValueError("incomplete connection trace")
        if not (listen <= seconds(ground["ready"][0]) and dial[-1] <= seconds(cave["ready"][0])):
            raise ValueError("readiness precedes connection")
        for attempt, failed, following in zip(dial, retry, dial[1:]):
            if not attempt <= failed < following:
                raise ValueError("non-monotonic retry")
            waits.append(following-failed)
        rows.append({"run": name, "listen_s": listen, "first_dial_s": dial[0],
                     "retry_count": len(retry), "gap_s": round(listen-dial[0], 4),
                     "observed_spacing_s": spacing,
                     "dial_relative_to_listen_s": round(spacing+dial[0]-listen, 4)})
    # Allow 100 ms for polling. A previously staggered pair that still
    # missed the first dial gets up to another 100 ms of jitter budget.
    # Spacing is measured start-to-start, not added to the previous run.
    # This is a
    # replay of fixed phase lengths. Launch spacing itself may change them.
    target = 0.0
    if waits:
        worst = max(row["gap_s"] for row in rows if row["retry_count"])
        if worst > 0:
            margin = 0.20 if any(row["retry_count"] and row["observed_spacing_s"]>=0.5
                                  and row["dial_relative_to_listen_s"]<0 for row in rows) else 0.10
            target = math.ceil((worst+margin)*10)/10
            # Do not suggest a pause longer than a short local retry.
            if target > min(2.0, min(waits)):
                target = 0.0
    return {"observations": rows, "target_spacing_s": target,
            "reconnect_intervals_s": [round(t, 4) for t in waits],
            "scope": "offline estimate only, no promise of wall-clock improvement"}

def wait_remaining(target, elapsed, wait=time.sleep):
    remaining = max(0.0, seconds(target)-seconds(elapsed))
    if target > 2.0:
        raise ValueError("invalid local spacing")
    if remaining:
        wait(remaining)
    return remaining

def start_pair(start, spacing=0.0, *, clock=time.perf_counter, wait=time.sleep):
    """Call the host's launcher twice. Its session owns teardown on every path.

    start(name) must return a handle with monotonic .start and .poll().
    Zero is the default. Do not delay the game thread or change reconnects.
    """
    target = seconds(spacing)
    if target > 2.0:
        raise ValueError("invalid local spacing")
    master = start("Master")
    def ensure_alive():
        if master.poll() is not None:
            raise RuntimeError("Master exited before Caves startup")
    ensure_alive()
    requested = wait_remaining(target, clock()-master.start, wait)
    if requested:
        ensure_alive()
    cave = start("Caves")
    return {"target": target, "requested_wait": round(requested, 5),
            "actual": round(seconds(cave.start-master.start), 5)}

# No shared memory, shard RPCs or new on-disk profile. The launcher supplies
# observations from the same map/config. All offsets are process-relative.
DYNAMIC_LIMIT = 2.8

def history_window(records):
    """Use the tail of a compatible launcher's observations, never wall-clock log text."""
    if not isinstance(records,dict):
        raise ValueError("expected a mapping of previously completed pairs")
    offsets=[]
    starts=[]
    failed=False
    for row in list(records.values())[-5:]:
        m,c=row["Master"],row["Caves"]
        first=seconds(m["lua"][0])
        listen=seconds(m["listen"][0])
        dial=seconds(c["dial"][0])
        if not 0 < first <= listen <= seconds(m["ready"][0]) or not 0 < dial <= seconds(c["ready"][0]):
            raise ValueError("bad world timing")
        analyze({"prior":row})
        offsets.append(listen-dial)
        starts.append(first)
        failed=failed or bool(c.get("retry"))
    if not starts:
        return dict(samples=0,reference_lua=None,gap=None,tail=0.18,deadline=2.35)
    # A slow Master historically needs more lead. A recent failed dial gets
    # more slack than a run that connected on its first attempt. Limit any
    # change so one outlier cannot impose a long sleep on another session.
    first=statistics.median(starts)
    gap=statistics.median(offsets)
    if max(offsets)<=0 and not failed:
        return dict(samples=len(starts),reference_lua=first,gap=gap,tail=0.0,deadline=0.0)
    tail=min(.65,max(.25 if failed else 0.0,gap+(.45 if failed else .18)-first))
    deadline=min(DYNAMIC_LIMIT,max(1.0,first+tail+.55))
    return dict(samples=len(starts),reference_lua=round(first,4),gap=round(gap,4),
                tail=round(tail,4),deadline=round(deadline,4))

def start_dynamic(start, history, read_master, *, clock=time.perf_counter, wait=time.sleep):
    """Explicit opt-in. read_master(handle) returns only this launch's live log.
    The host owns process lifetimes, storage, private ports and cancellation.
    A missing signal, partial log or unsupported build cannot hold Caves forever.
    """
    window=history_window(history)
    master=start("Master")
    deadline=master.start+window["deadline"]
    trigger="no-lead" if not window["deadline"] else "timeout"
    observed=None
    slept=0.0
    while True:
        if master.poll() is not None:
            raise RuntimeError("Master exited before Caves startup")
        now=clock()
        if now>=deadline:
            break
        try:
            text=read_master(master)
        except OSError:
            text=""
        if not isinstance(text,str):
            raise ValueError("expected current Master log text")
        if re.search(r"(?m)^(?:\[\d+:\d\d:\d\d\]:[ \t]*)?\[Shard\] Shard server started\b",text):
            trigger="listening"
            break
        if observed is None and re.search(r"(?m)^(?:\[\d+:\d\d:\d\d\]:[ \t]*)?LOADING LUA[ \t\r]*$",text):
            observed=round(seconds(clock()-master.start),5)
            trigger="lua"
            deadline=min(deadline,master.start+observed+window["tail"])
        remaining=deadline-clock()
        if remaining<=0:
            break
        step=min(.04,remaining)
        wait(step)
        slept+=step
    if master.poll() is not None:
        raise RuntimeError("Master exited during coordination")
    cave=start("Caves")
    return dict(trigger=trigger,observed_lua_s=observed,window=window,
                target=round(deadline-master.start,5) if trigger!="listening" else 0,
                requested_wait=round(slept,5),actual=round(seconds(cave.start-master.start),5))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phases", type=Path, help="server-phases.json from paired startup runs")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--wait", action="store_true", help="opt-in fixed delay in this process only")
    mode.add_argument("--dynamic-plan", action="store_true",
                      help="print the adaptive timing window only, without waiting or launching DST")
    parser.add_argument("--reference", help="select one compatible earlier run, e.g. P2")
    parser.add_argument("--elapsed", type=float, default=0.0,
                        help="seconds since launching Master, before invoking this tool")
    args = parser.parse_args()
    at = time.monotonic()
    records = json.loads(args.phases.read_text("utf-8-sig"))
    if args.reference is not None:
        if args.reference not in records:
            parser.error("reference run not found in input")
        records = {args.reference: records[args.reference]}
    result = history_window(records) if args.dynamic_plan else analyze(records)
    if args.wait:
        total = seconds(args.elapsed) + (time.monotonic()-at)
        result["requested_sleep_s"] = wait_remaining(result["target_spacing_s"], total)
    print(json.dumps(result, ensure_ascii=False, indent=2))

if __name__ == "__main__":
    main()
