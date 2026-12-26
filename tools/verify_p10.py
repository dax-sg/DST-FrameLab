"""Recompute P9/P10 measurements from archived events, without launching DST.
Usage: python -B tools/verify_p10.py <04-核验> [--source SOURCE] [--baseline MODS]
The parent folder must contain 01-本地模组 and 03-压缩包.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import statistics
import zipfile

from analyze_scheduler import load, summary
from analyze_p10 import compute


def require(cond, label):
    if not cond:
        raise ValueError(label)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def files(path):
    result = {}
    for f in path.rglob("*"):
        require(f.resolve() == f and not f.lstat().st_file_attributes & 0x400, str(f))
        if f.is_file():
            result[f.relative_to(path).as_posix()] = digest(f.read_bytes())
    return result


def fields(text):
    return dict(re.findall(r"(\w+)=([^\s]+)", text))


def close(a, b):
    return math.isclose(a, b, rel_tol=1e-8, abs_tol=0.000001)


def measure(events):
    raw = events["observed"]

    def rows(tag):
        return [fields(s) for _, s in raw if s.startswith(tag + " ")]

    samples, hud = rows("SAMPLE"), rows("HUD")
    require(len(hud) == len(samples) == 3 and raw[-1][1] == "PASS trip", "trip")
    require(any(s == "PANEL true true" for _,s in raw), "panel")
    require([r["dest"] for r in samples] == ["forest", "cave", "forest"], "worlds")
    for i, r in enumerate(samples):
        require(r["joint"] == r["ready"] == "true" and r["owner"] == "r3" and
                r["physics"] == r["skip"] == r["fallback"] == r["disabled"] == "0" and
                r["host"] == "3.7.0" and int(r["tween"]) > 0 and int(r["elements"]) > 0 and
                int(r["success"]) == i and r["phase"] == "idle", "client sample")
    t = {s.split()[0]:fields(s) for vs in events["ticks"].values() for s in vs}
    require(len(t) == 6, "server pairs")
    for r in t.values():
        require(r["physics"] == r["skip"] == r["delta"] == "0" and r["game"] == "768736"
                and r["players"] == "1" and r["modules"] == "13", "server sample")
    def diff(k):
        return sum(float(t["B"+i][k])-float(t["A"+i][k]) for i in "123")
    def avg(k):
        return sum(float(s[k]) for s in samples)
    moves = [x[0].split() for x in events["moves"]]
    require(len(moves) == 2 and all(m[0] == "true" for m in moves), "migrations")
    start = [float(rows("JOIN")[0]["ms"])] + [float(m[1]) for m in moves]
    d = dict(menu=raw[0][0], fps=1000*avg("frames")/avg("duration"), tps=1000*diff("tick")/diff("ms"))
    for k, end, origin in zip(("join", "cave", "return"), hud, start):
        d[k] = (float(end["ms"])-origin)/1000
    h, = map(fields,events["heavy"])
    g, = rows("HEAVY")
    require(h["physics"] == h["skip"] == g["physics"] == g["skip"] == "0" and
            int(h["sum"]) == 90*64*576 and int(h["batches"]) == 90, "dense probe")
    d.update(tps_heavy=round(int(h["ticks"])*1000/float(h["ms"]),5),
             fps_heavy=float(g["fps"]), batch_sum_ms=float(h["busy"]),
             worst_batch_ms=float(h["max"]), except_slowest_ms=float(h["busy"])-float(h["max"]))
    return d


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("records", type=Path)
    cli.add_argument("--source", type=Path)
    cli.add_argument("--baseline", type=Path, help="P9 parent of FrameLabClient and FrameLab")
    args = cli.parse_args()
    root = args.records.resolve(strict=True)
    def read(name):
        return json.loads((root/name).read_text("utf-8-sig"))
    p10, src = read("mod-files.json"), read("source-files.json")
    require(files(root.parent/"01-本地模组") == p10 and len(p10) == 46, "runtime")
    if args.source:
        require(files(args.source.resolve(strict=True)) == src, "source")
    old = read("P9-test.json")
    if args.baseline:
        require(files(args.baseline.resolve(strict=True)) == old["runtime_files"], "baseline")
    metrics = read("metrics.json")
    host = read("preflight.json")
    slices = compute(root)
    require(slices == read("stages.json"), "stages")
    require(host["eligible"] and host["luajit2"]["version"] == "3.7.0", "preflight")
    for version in ("P9","P10"):
        rec, events = read(version+"-test.json"), read(version+"-events.json")
        require(rec["config"] == old["config"] and rec["save_hashes"] == old["save_hashes"]
                and len(rec["save_hashes"]) == 22, "matched inputs")
        require(rec["config"]["probe"] == digest((root/"隔离用探针.lua.txt").read_bytes()), "probe")
        if version == "P10":
            require(rec["runtime_files"] == p10, "staged files")
            require([s["world"] for s in rec["resources"]["Client"]] == [2,4,6], "generation")
            rr = [s for seq in rec["resources"].values() for s in seq]
            require(len(rr) == 6 and all(s["revision"] == 81001 and s["space"] <= s["peak"]
                     and s["lanes"] <= s["cap"] for s in rr), "module counters")
        for role, images in rec["modules"].items():
            dll = "FrameLabClient/FrameLabClient.dll" if role=="Client" else "FrameLab/FrameLabWorld.dll"
            require(all(image["isolated"] for image in images.values()), "paths")
            require(images[dll.split("/")[1].lower()]["sha"] == rec["runtime_files"][dll], dll)
            require(images["lua51ds.dll"]["sha"] == host["luajit2"]["standard_vm"], "normal VM")
            if role=="Client":
                require(images["dst_animation_tween.dll"]["sha"] == host["workshop_tween"]["dll"], "tween")
        batches = [{k:float(v) for k,v in fields(row).items()} for row in events["batches"]]
        require(batches == rec["batch_rows"] and len(batches)==90, "timed batches")
        require(all(r["i"]==i and r["hits"]==64*576 and r["order"]>0 and r["us"]>0
                    for i,r in enumerate(batches,1)), "ordered result samples")
        require(all(r["calls"]==64 and r["engine"]+r["replay"]==64 for r in batches), "find accounting")
        if version=="P10":
            require(sum(r["replay"] for r in batches)>0, "live exact replay")
            for shard in ("Master","Caves"):
                mark, = read(version+"-server.json")[shard]["resident"]
                require(0<mark["retained"]<mark["decoded"] and mark["unmapped"]>0
                        and mark["sources"]==4120, shard+" fold")
        for role,rows in read(version+"-memory.json").items():
            m = rec["memory_200ms"][role]
            require(len(rows)==m["samples"] and all(round(max(r[i] for r in rows)/2**20,2)==m[k]
                    for i,k in enumerate(("max_working_set_MiB","peak_working_set_MiB","max_private_MiB"),1)), role)
        p = read("performance.json")[version]
        costs=sorted(b["us"]/1000 for b in batches)
        require(close(p["median_ms"],statistics.median(costs)) and close(p["q95_ms"],costs[85])
                and close(p["max_ms"],max(costs)) and
                all(p[k]==sum(b[k] for b in batches) for k in ("engine","replay","calls","hits")), "tail")
        d = measure(events)
        require(abs(sum(r["us"] for r in batches)/1000-d["batch_sum_ms"])<0.001 and
                abs(max(r["us"] for r in batches)/1000-d["worst_batch_ms"])<0.001, "batch timings")
        d["pair"] = read(version+"-server.json")["timing"]["total_s"]
        require(d.keys() == metrics[version].keys() and
                all(close(x,metrics[version][k]) for k,x in d.items()), version+" metrics")
        q = summary(load(root/("scheduler-"+version+".json.gz")))
        require(q == read("scheduler-summary.json")[version] and not q["common_cycle_plateaus"], "scheduler")
        require(all(abs(b["us"]-b["first"]-b["mid"]-b["endpart"])<0.004 and
                    b["cycles"]==b["cycle1"]+b["cycle2"]+b["cycle3"] and b["pf"]>=0
                    for b in batches), "timing decomposition")
        require(events["clock"]==["true"] and rec["timing_clock"]==events["clock"] and
                all(min(b["cycle1"],b["cycle2"],b["cycle3"])>0 and b["engine"]==2 and
                    b["replay"]==62 and b["order"]==old["batch_rows"][0]["order"]
                    for b in batches), "live order and cycles")
        details=read("tail.json")[version]
        phase=slices[version]
        require(phase["query"]==details["totals"] and phase["peak_id"]==p["max_i"] and
                phase["join_qpc_ms"]==details["QPC_ms"] and
                phase["join_log_ms"]==details["polled_ms"] and
                close(sum(phase["master_ms"].values())/1000,d["pair"]) and
                close(sum(phase["join_qpc_ms"].values())/1000,d["join"]),"slices")
        require(read(version+"-server.json")["modoverrides_sha256"]==
                read("P9-server.json")["modoverrides_sha256"],"server options")
        if version=="P10":
            for shard in ("Master","Caves"):
                mark, = read(version+"-server.json")[shard]["resident"]
                require(mark["hot_reads"]>0 and mark["hot_bytes"]>0 and mark["fold_us"]>=0 and
                        read(version+"-server.json")[shard]["done"][0]<=mark["time_s"]<=
                        read(version+"-server.json")[shard]["world"][0],"handoff")
    observer = read("probe-config.json")
    require(digest((root/"服务端分段探针.lua.txt").read_bytes())==observer["files"]["modmain.lua"],"observer")
    boot = read("boot.json")
    for shard in ("Master","Caves"):
        reference = boot["P9"][shard]["prefab"]
        for version in ("P9","P10"):
            record = boot[version][shard]
            stages = record["prefab"]
            require([r["stage"] for r in stages]==["FRONTEND","BACKEND"], "prefab stages")
            for x,y in zip(reference, stages):
                require(all(x[k]==y[k] and y[k]>0 for k in ["files","reads","registered","assets"])
                        and y["reads"]==y["files"], "workload")
                require(abs(y["total"]-y["load"]-y["body"]-y["register"])<.002
                        and y["elapsed"]>=y["total"] and 0<y["special"]<=y["file_max"],"prefab costs")
            if version=="P10":
                require(record["scope"][0]["filter"]=="ready" and
                        record["scope"][0]["release_errors"]==0, "stock filter")
                layout, = record["layout"]
                require(layout["files"]>0 and layout["saved_source"]>0 and
                        layout["failed"]==0 and record["pin"][0]["pinned"]==1,"startup")
    grids = read("layouts.json")
    require(grids["fields"]>grids["cells"]>grids["changed"]>0 and grids["saved"]>0, "layouts")
    offline=read("startup_offline.json")
    require(len(offline)==5, "offline groups")
    for name, item in offline.items():
        rows=item["records"]
        if name=="pin":
            require(len(rows)==7,"pin pairs")
            pairs=[(r["full_us"]/1000,r["pin_us"]/1000) for r in rows]
        else:
            require(len(rows)==9 and all(r["calls"]==r["literals"]*6 and
                    r["hits"]==rows[0]["hits"] and
                    name=="assets-jit%d-dedicated%d"%(r["jit"],r["dedicated"]) for r in rows),
                    "filter pairs")
            pairs=[(r["stock_ms"],r["candidate_ms"]) for r in rows]
        require(close(item["baseline_ms"], statistics.median(p[0] for p in pairs)) and
                close(item["candidate_ms"],statistics.median(p[1] for p in pairs)) and
                close(item["median_pct"],statistics.median((b/a-1)*100 for a,b in pairs)), name)
    require(len(grids["pairs_ms"])==7 and close(grids["median_pct"],
        statistics.median(100*(b/a-1) for a,b in grids["pairs_ms"])), "layout timings")
    dense=read("density.json")
    require(dense["vm"]==host["luajit2"]["standard_vm"] and len(dense["measurements"])==8,"VM")
    for name, item in dense["measurements"].items():
        pairs=item["ns"]
        require(len(pairs)==19 and all(a>0 and b>0 for a,b in pairs) and
                all(close(item[key], statistics.median(seq))
                    for key,seq in zip(("p9","p10"),zip(*pairs))) and
                close(item["delta_pct"], statistics.median(100*(b/a-1) for a,b in pairs))
                and sum(b<a for a,b in pairs)==item["wins"],name)
    for k,delta in metrics["delta"].items():
        require(close(metrics["P10"][k]-metrics["P9"][k],delta),k)
    hot = read("hot.json")
    require(hot["peer"] and hot["repeats"]==11 and len(hot["cases"])==17, "hot pairs")
    for name,s in hot["cases"].items():
        pairs = s["pairs_ns"]
        med = statistics.median(100*(b/a-1) for a,b in pairs)
        require(len(pairs)==len(s["checksum"])==11 and close(med,s["paired_delta_pct"])
                and sum(b<a for a,b in pairs)==s["wins"],name)
    items = read("packages.json")
    require(len(items)==3 and {i["role"] for i in items}=={"source","client","server"}, "packages")
    for info in items:
        archive = root.parent/"03-压缩包"/info["file"]
        require(digest(archive.read_bytes())==info["sha256"], archive.name)
        with zipfile.ZipFile(archive) as z:
            expected = ({info["prefix"]+"/"+k:v for k,v in src.items()} if info["role"]=="source"
                        else {k:v for k,v in p10.items() if k.startswith(info["prefix"]+"/")})
            require(len(z.infolist())==len(expected)==info["files"] and
                    {i.filename:digest(z.read(i)) for i in z.infolist()}==expected, "archive members")
    iso=read("isolation.json")
    require(all(not v for k,v in iso["postcheck"].items() if k.startswith("remaining_")), "isolation")
    require(len(iso["sessions"])==3 and all(run["status"]=="removed" and
            all(not p["code"] and not p["forced"] and not p["focus"] for p in run["processes"].values())
            for run in iso["sessions"]), "exit")
    require(read("cleanup.json")["removed"],"scratch")
    print("PASS P9 -> P10 | matched 22 files | 6 samples | 8 prefab stages | 180 timed batches | 187 + 152 pairs | 3 archives")


if __name__=="__main__":
    main()
