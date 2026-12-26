"""Offline P16 matched-run verification. Pass 04-核验. No game, network or writes."""
import argparse
import hashlib
import json
from pathlib import Path
import re


def require(ok, why):
    if not ok:
        raise ValueError(why)


def fields(s):
    return dict(re.findall(r"(\w+)=([^\s]+)", s))


def verify(root):
    def read(name):
        return json.loads((root / name).read_text(encoding="utf-8-sig"))

    pair = {v: read(v + "-test.json") for v in ("P15", "P16")}
    a, b = pair.values()
    require(a["config"] == b["config"], "unmatched client or server settings")
    require(a["save_hashes"] == b["save_hashes"] and a["save_hashes"], "unmatched saves")
    require(a["config"]["options"]["R3Batch"] == a["config"]["options"]["FastJump"] == 1, "R3 / jump")
    hosts = read("preflight.json")
    require(hosts["eligible"] and hosts["luajit2"]["version"] == "3.7.0", "host")
    mods = read("mod-files.json")
    for f, sha in mods.items():
        require(hashlib.sha256((root.parent/"01-本地模组"/f).read_bytes()).hexdigest() == sha, f)
    require(b["runtime_files"] == mods and sum(f.endswith(".dll") for f in mods) == 2, "packaged files")
    require(read("rebuild.json")["runtime"] == mods, "rebuilt files")
    evidence = read("shutdown-and-compat.json")
    peers = read("workshop-inputs.json")
    require(set(evidence) == {"seed", "P15", "P16", "P16-wild"}, "session set")
    ownership = read("wild-ownership.json")
    require(ownership["first_launch_without_saved_index"]["accepted"] is False, "no false handoff")
    require(any("V3 Initialized (enabled=on" in x for x in ownership["evidence"]) and
            any("GL resources ready" in x for x in ownership["evidence"]), "WildRender GL")
    require(ownership["enabled_index"]["entries"] == evidence["P16-wild"]["mods"]["mods"], "enabled profile")
    isolation = read("isolation.json")
    require(isolation["formal_monitored_paths_unchanged"] and isolation["sessions"] == len(isolation["details"]), "scope")
    for key in ("remaining_rule_names", "remaining_app_filters", "remaining_processes"):
        require(isolation[key] == 0, key)
    for role in ("client", "server"):
        text = (root / (role + "-tests.log")).read_text(encoding="utf-8")
        require("Physics precision: 11232 cases, 0 differences" in text, role + " precision")
    for tag, run in evidence.items():
        require(run["firewall"] == "removed", tag + " firewall")
        for role in ("Master", "Caves"):
            s = run["shards"][role]
            require(s["clean"] and s["lua_closed"] >= 1, role + " " + tag)
            require(re.fullmatch(r"\[\d\d:\d\d:\d\d\]: Shutting down", s["end"]), role + " shutdown")
        for e in run["exit"].values():
            require(e["code"] == 0 and not e["forced"] and not e["focus"], tag + " exit")
        if tag == "seed":
            continue
        wild = tag == "P16-wild"
        ver = tag.split("-")[0]
        require(run["request144"] >= 1 and run["save"] == a["save_hashes"], tag + " input")
        require(run["files"] == pair[ver]["runtime_files"], tag + " files")
        for role in ("Client", "Master", "Caves"):
            images = run["images"][role]
            lib = "FrameLabClient/FrameLabClient.dll" if role == "Client" else "FrameLab/FrameLabWorld.dll"
            require(all(x["isolated"] for x in images.values()), role + " process")
            require(images[lib.split("/")[1].lower()]["sha"] == run["files"][lib], role + " DLL")
            require(images["lua51ds.dll"]["sha"] == hosts["luajit2"]["standard_vm"], "standard VM")
        images = run["images"]["Client"]
        require(images["dst_animation_tween.dll"]["sha"] == peers["tween"]["sha256"], "Workshop Tween")
        require(("plugin_dst_batch.dll" in images) == wild, tag + " renderer")
        if wild:
            require(images["plugin_dst_batch.dll"]["sha"] == peers["wild"]["sha256"], "Workshop WildRender")
        events = run["events"]
        require("PASS trip" in events and "PANEL true true" in events, tag + " panel")
        require(any(l.startswith("PANEL pages=" + ("6 " if ver == "P15" else "7 ")) for l in events), tag + " pages")
        rows = [fields(l) for l in events if l.startswith("SAMPLE ")]
        require([r["dest"] for r in rows] == (["forest"] if wild else ["forest", "cave", "forest"]), tag + " travel")
        for i, row in enumerate(rows):
            require(row["ready"] == "true" and row["build"] == ("11300" if ver == "P15" else "11400"), "client")
            require(row["skip"] == row["physics"] == row["fallback"] == "0", "precision or fallback")
            require(int(row["success"]) == i and int(row["tween"]) > 0 and int(row["elements"]) > 0, tag + " Tween")
            if wild:
                require(row["owner"] == "wildrender" and row["r3"] == "-2" and row["saved"] == "0", "handoff")
            else:
                require(row["owner"] == "r3" and row["joint"] == "true" and int(row["saved"]) > 0, "joint")
        ticks = [fields(t) for group in run["ticks"].values() for t in group]
        require(len(ticks) == 2 * len(rows), tag + " ticks")
        for t in ticks:
            require(t["build"] == ("11100" if ver == "P15" else "11101") and t["skip"] == t["physics"] == "0", "server")
        if tag == "P16":
            data = [fields(l) for l in events if l.startswith("P16DATA ")]
            require(len(data) == 3, "timing samples")
            for d in data:
                require(d["target"] == "144" and float(d["present"]) > 0, "configured vs measured")
                require(0 < int(d["count"]) <= 120 and 0 < int(d["p50"]) <= int(d["p95"]) <= int(d["p99"]), "percentiles")
    for tag, run in pair.items():
        require(all(r["bad"] == r["skip"] == r["physics"] == 0 and r["valid"] for r in run["dense_server"]) and run["dense_server"], tag + " density")
        rows = run["samples"]
        fps = sum(r["frames"] for r in rows)*1000/sum(r["duration"] for r in rows)
        tps = sum(r["ticks"] for r in rows)*1000/sum(r["server_elapsed_ms"] for r in rows)
        h = run["hud_ms"]
        m = run["migration_ms"]
        measurements = dict(fps=fps, tps=tps, join=(h[0]-run["connect_ms"])/1000,
                            cave=(h[1]-m[0])/1000)
        measurements["return"] = (h[2]-m[1])/1000
        for name, actual in measurements.items():
            require(abs(actual-run["measurements"][name]) < .000002, name)
    gl = (root/"angle.log").read_text(encoding="utf-8", errors="replace")
    require(gl.count("P16 EGL two recoveries") == gl.count("R3 offscreen comparison OK") == 5, "ANGLE")
    require(gl.count("diffBytes=0 peak=0") == gl.count("diffBytes=") >= 50, "pixel output")
    print("PASS P16 paired builds, identical saves & role options, native shaders, Workshop owners, frame samples and shutdown")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path)
    verify(parser.parse_args().evidence)
