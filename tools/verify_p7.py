"""Recompute P6.1/P7 measurements from archived events, without launching DST.
Usage: python -B tools/verify_p7.py <04-核验> [--source SOURCE] [--baseline MODS]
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
    cli.add_argument("--baseline", type=Path, help="P6.1 parent of FrameLabClient and FrameLab")
    args = cli.parse_args()
    root = args.records.resolve(strict=True)
    def read(name):
        return json.loads((root/name).read_text("utf-8-sig"))
    p7, src = read("mod-files.json"), read("source-files.json")
    require(files(root.parent/"01-本地模组") == p7 and len(p7) == 46, "runtime")
    if args.source:
        require(files(args.source.resolve(strict=True)) == src, "source")
    old = read("P61-test.json")
    if args.baseline:
        require(files(args.baseline.resolve(strict=True)) == old["runtime_files"], "baseline")
    metrics = read("metrics.json")
    host = read("preflight.json")
    require(host["eligible"] and host["luajit2"]["version"] == "3.7.0", "preflight")
    for version in ("P61","P7"):
        rec, events = read(version+"-test.json"), read(version+"-events.json")
        require(rec["config"] == old["config"] and rec["save_hashes"] == old["save_hashes"]
                and len(rec["save_hashes"]) == 22, "matched inputs")
        require(rec["config"]["probe"] == digest((root/"隔离用探针.lua.txt").read_bytes()), "probe")
        if version == "P7":
            require(rec["runtime_files"] == p7, "staged files")
            require([s["world"] for s in rec["resources"]["Client"]] == [2,4,6], "generation")
            rr = [s for seq in rec["resources"].values() for s in seq]
            require(len(rr) == 6 and all(s["revision"] == 80701 and s["space"] <= s["peak"]
                     and s["lanes"] <= s["cap"] for s in rr), "module counters")
        for role, images in rec["modules"].items():
            dll = "FrameLabClient/FrameLabClient.dll" if role=="Client" else "FrameLab/FrameLabWorld.dll"
            require(all(image["isolated"] for image in images.values()), "paths")
            require(images[dll.split("/")[1].lower()]["sha"] == rec["runtime_files"][dll], dll)
            require(images["lua51ds.dll"]["sha"] == host["luajit2"]["standard_vm"], "normal VM")
            if role=="Client":
                require(images["dst_animation_tween.dll"]["sha"] == host["workshop_tween"]["dll"], "tween")
        d = measure(events)
        d["pair"] = read(version+"-server.json")["timing"]["total_s"]
        require(d.keys() == metrics[version].keys() and
                all(close(x,metrics[version][k]) for k,x in d.items()), version+" metrics")
        q = summary(load(root/("scheduler-"+version+".json.gz")))
        require(q == read("scheduler-summary.json")[version] and not q["common_cycle_plateaus"], "scheduler")
    for k,delta in metrics["delta"].items():
        require(close(metrics["P7"][k]-metrics["P61"][k],delta),k)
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
                        else {k:v for k,v in p7.items() if k.startswith(info["prefix"]+"/")})
            require(len(z.infolist())==len(expected)==info["files"] and
                    {i.filename:digest(z.read(i)) for i in z.infolist()}==expected, "archive members")
    iso=read("isolation.json")
    require(all(not v for k,v in iso["postcheck"].items() if k.startswith("remaining_")), "isolation")
    require(len(iso["sessions"])==3 and all(run["status"]=="removed" and
            all(not p["code"] and not p["forced"] and not p["focus"] for p in run["processes"].values())
            for run in iso["sessions"]), "exit")
    require(read("cleanup.json")["removed"],"scratch")
    print("PASS P6.1 -> P7 | matched 22 files | 6 samples | 2 dense probes | 187 pairs | 3 archives")


if __name__=="__main__":
    main()
