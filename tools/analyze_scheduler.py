"""Offline analysis for FrameLab's opt-in isolated Win64 launcher sampler.

    python.exe -B tools/analyze_scheduler.py scheduler.json
    python.exe -B tools/analyze_scheduler.py scheduler-P61.json.gz

No game or Steam access. Durations are lower bounds within observed samples.
Never equate unchanged coarse user+kernel CPU seconds to stopped execution.
"""
import argparse
import gzip
import json
import itertools
import statistics
from pathlib import Path


def series(data, role):
    start = data["starts"][role]
    last = -1
    for row in data["samples"]:
        if row["t"] <= last:
            raise ValueError("non-monotone observation")
        last = row["t"]
        state = row["roles"].get(role)
        if state and state[8]:
            yield (row["t"] - start, state)


def spans(points, key, seconds, max_interval):
    # Gaps (including final cleanup waits) cannot be evidence of a stall.
    current = []
    for t, state in points:
        if current and (key(state) != key(current[-1][1]) or t-current[-1][0] > max_interval):
            if current[-1][0] - current[0][0] >= seconds:
                yield current
            current = []
        current.append((t, state))
    if current and current[-1][0] - current[0][0] >= seconds:
        yield current


def summary(data, seconds=1.5, max_interval=0.65):
    if seconds <= 0 or max_interval <= 0 or data.get("errors"):
        raise ValueError("invalid threshold or sampler errors")
    groups = {}
    origin = data["starts"].get("Master", 0)
    for role, start in data["starts"].items():
        points = list(series(data, role))
        if len(points) < 2:
            raise ValueError("insufficient observations: " + role)
        gaps = [y[0] - x[0] for x, y in zip(points, points[1:])]
        def describe(group):
            a, x = group[0]
            b, y = group[-1]
            observed = [p[10] for _,p in group if len(p)>10 and 'cycle' in p[10]]
            return dict(begin=round(a,5), end=round(b,5), duration=round(b-a,5),
                        from_master=round(start-origin+a,5), until_master=round(start-origin+b,5),
                        main_state_wait=list(x[8][:2]), states=x[9], threads=x[7],
                        process_cycles=y[0]-x[0], main_switches=y[8][3]-x[8][3],
                        io_calls=(y[2]+y[3])-(x[2]+x[3]), wait_chain_count=len(observed),
                        cycle_seen=any(r["cycle"] for r in observed) if observed else None)
        cycles = [describe(g) for g in spans(points, lambda r:r[0], seconds, max_interval)]
        unchanged = [describe(g) for g in spans(points, lambda r:r[8][3], seconds, max_interval)]
        groups[role] = dict(n=len(points), begin=round(points[0][0],5), end=round(points[-1][0],5),
            largest_gap=round(max(gaps),5), blind_gaps=sum(d > max_interval for d in gaps),
            stationary_cycles=cycles, initial_thread_unchanged=unchanged,
            sampled_wait_chains=sum(len(v)>10 for _,v in points),
            wait_chain_cycles=sum(len(v)>10 and v[10].get("cycle", False) for _,v in points),
            suspended_thread_samples=sum(("5/5" in v[9] or "5/12" in v[9]) for _,v in points))
    both = []
    if "Master" in groups and "Caves" in groups:
        for a, b in itertools.product(groups["Master"]["stationary_cycles"], groups["Caves"]["stationary_cycles"]):
            lo=max(a["from_master"],b["from_master"])
            hi=min(a["until_master"],b["until_master"])
            if hi-lo >= seconds:
                both.append(dict(begin=lo,end=hi,duration=round(hi-lo,5)))
    refs = [v for _,v in data.get("reference_ms",[])]
    return dict(threshold_s=seconds, gap_cutoff_s=max_interval, roles=groups,
        common_cycle_plateaus=both, reference_max_ms=max(refs, default=None),
        mean_sample_us=round(statistics.mean(r["cost_us"] for r in data["samples"]),2))


def load(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="utf-8-sig") as stream:
        return json.load(stream)


def test():
    def point(value):
        return [value,1,0,0,0,0,1,1,[5,6,0,7,0,6],{"5/6":1}]
    data = dict(starts={"Master":0.0,"Caves":0.4},samples=[
        dict(t=i*0.2,cost_us=1,roles={"Master":point(0),"Caves":point(i),"Client":point(0)})
        for i in range(12)])
    s = summary(data)
    if s["common_cycle_plateaus"] or not s["roles"]["Caves"]["initial_thread_unchanged"]:
        raise RuntimeError("other workers still progressed")
    for r in data["samples"]:
        r["roles"]["Caves"][0] = 0
    if summary(data)["common_cycle_plateaus"] != [dict(begin=0.0,end=2.2,duration=2.2)]:
        raise RuntimeError("alignment")
    data["samples"] = data["samples"][:4] + data["samples"][-4:]
    if summary(data)["common_cycle_plateaus"]:
        raise RuntimeError("sampling gap misclassified")
    print("PASS worker progress, process overlap, clock alignment and sample gaps")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", nargs="?", type=Path)
    parser.add_argument("--self-test",action="store_true")
    args = parser.parse_args()
    if args.self_test:
        test()
    if args.trace:
        print(json.dumps(summary(load(args.trace)),indent=2))
    elif not args.self_test:
        parser.error("supply a trace or --self-test")
