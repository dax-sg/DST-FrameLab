"""Read-only verification of P16.3 packages and saved evidence. No game launch."""
import argparse
import hashlib
import json
import os
import re
import zipfile
from pathlib import Path, PurePosixPath


def check(value, label):
    if not value:
        raise SystemExit("FAILED " + str(label))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def files(path):
    check(path.is_dir() and not path.is_symlink(), path)
    result = {}
    for root, dirs, names in os.walk(path):
        for name in dirs + names:
            f = Path(root) / name
            check(not f.is_symlink() and not (getattr(f.lstat(), "st_file_attributes", 0) & 1024), f)
        for name in names:
            f = Path(root) / name
            result[f.relative_to(path).as_posix()] = digest(f.read_bytes())
    return result


def archive(path, top, manifest):
    check(path.is_file() and path.name == str(PurePosixPath(path.name)), path)
    with zipfile.ZipFile(path) as f:
        required = {top + "/" + k: v for k, v in manifest.items()}
        check(len(f.namelist()) == len(required) and set(f.namelist()) == set(required), path.name)
        for name, h in required.items():
            check(".." not in PurePosixPath(name).parts and "\\" not in name and not name.startswith("/"), name)
            check(digest(f.read(name)) == h, name)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("folder", type=Path, help="directory containing 01 through 04")
    ap.add_argument("--source", type=Path, help="also compare the unpacked source folder")
    args = ap.parse_args()
    folder = args.folder.resolve()
    proof = folder / "04-核验"

    def get(name):
        return json.loads((proof / (name + ".json")).read_text(encoding="utf-8-sig"))

    source, mods = get("source-files"), get("mod-files")
    if args.source:
        check(files(args.source.resolve()) == source, "unpacked source")
    check(files(folder / "01-本地模组") == mods, "unpacked mods")
    check(not any(n.lower().endswith((".dll", ".exe", ".zip", ".dmp", ".log", ".pyc")) for n in source), "clean source package")
    check(digest(Path(__file__).read_bytes()) == source["tools/verify_p163.py"], "verifier identity")
    packs = get("packages")
    check(set(packs) == {"FrameLab", "FrameLabClient", "source"}, "package roles")
    for role, info in packs.items():
        name = info["filename"]
        check(Path(name).name == name and ":" not in name and "\\" not in name, name)
        path = folder / "03-压缩包" / name
        items = source if role == "source" else {k[len(role)+1:]: v for k,v in mods.items() if k.startswith(role + "/")}
        if role != "source":
            check(len(items) == 23 and sum(k.lower().endswith(".dll") for k in items) == 1, role)
            check(info["prefix"] == role, role)
        check(digest(path.read_bytes()) == info["sha256"] and len(items) == info["count"], name)
        archive(path, info["prefix"], items)

    reg = get("panel-regression")
    check(reg["candidate_sha"] == mods["FrameLabClient/framelab_panel.lua"], "tested panel")
    for mode in ("-jon", "-joff"):
        old, new = (reg["controls"][k+mode] for k in ("workshop","p163"))
        check(old["exit"] != 0 and "CONTROL_PAGELEFT" in old["result"] and ":123:" in old["result"], "baseline crash")
        check(new["exit"] == 0 and "PASS controls 0..103" in new["result"], "input regression")
    tests, live = get("offline"), get("live")
    check(len(tests["ctest_passed"]) == 28 and len(tests["return_codes"]) >= 19 and not any(tests["return_codes"].values()), "offline tests")
    for role, rec in tests["native"].items():
        check(rec["kernel_failed"] == rec["differences"] == rec["packet_failures"] == 0 and rec["physics_cases"] == 11232, role)
    check(tests["script_sets"]["ds"]["member_digest"] == tests["script_sets"]["game"]["member_digest"], "scripts")
    check(tests["r3_offscreen"]["comparisons"] == tests["r3_offscreen"]["identical"] == 61, "render comparisons")
    check(live["revision"] == 81604 and live["build"] == 768999, "build")
    check(live["runs"]["zh3"]["options"] == get("local-diagnosis")["saved_client_options"], "saved options")
    info = get("preflight")
    check(info["eligible"] and info["luajit2"]["version"] == "3.7.1", "preflight")
    for name, num in (("trip2",4),("zh3",5)):
        current = live["runs"][name]
        state = live["attempts"][name]
        check(state["pass"] and state["firewall"] == "removed" and not state["dumps"] and state["unchanged_installed_markers"], name)
        check(current["products"] == mods, "live package " + name)
        for role in ("Client","Master","Caves"):
            proc = state["exit"][role]
            check(proc["code"] == 0 and not proc["forced"] and proc["focus"] == 0, role)
            check(not any(current["errors"][role].values()), role + " log")
            binaries = current["modules"][role]
            key = "FrameLabClient/FrameLabClient.dll" if role == "Client" else "FrameLab/FrameLabWorld.dll"
            check(binaries[key.split("/")[-1].lower()] == mods[key], role + " DLL")
            check(binaries["lua51ds.dll"] == info["luajit2"]["standard_vm"], role + " VM")
            check(binaries["winmm.dll"] == info["luajit2"]["workshop_winmm"], role + " bootstrap")
            if role == "Client":
                check(binaries["dst_animation_tween.dll"] == info["workshop_tween"]["dll"], "tween")
                continue
            remote = [v for v in current["events"][role] if v.startswith("[FL163] ")]
            check(len(remote) > 1 and any("users=1" in v for v in remote), role + " player")
            check(all(all(x in v for x in ("game=768999","rev=81604","native=true","skip=0","phy=0","disabled=0","health=ok","join=true","saves=ready","ai=true","brain=true","modules=13")) for v in remote), role)
            if name == "zh3":
                check(any("users=1" in v and "jit=true cpu=active" in v for v in remote), role + " CPU")
        t = "\n".join(current["events"]["Client"])
        check(t.count("PANEL pages=7") == num and t.count("close=passed") == num, "panel")
        check(t.count("rebuilt=passed controls=passed") == 3 and t.count("badge=true controls=passed") == num, "control path")
        lines = [v for v in current["events"]["Client"] if v.startswith("[FL8] " + ("SAMPLE " if name == "trip2" else "PEERPLAY "))]
        check(len(lines) == 3, "sample count")
        for j, dest in enumerate(("forest","cave","forest")):
            line = lines[j]
            check(all(x in line for x in ("n=%d dest=%s"%(j+1,dest), "disabled=0", "skip=0")), "world sample")
            check(re.search(r"tween=[1-9]\d* elements=[1-9]\d*",line), "interpolation")
            if name == "trip2":
                check("r3=3 joint=true" in line and ("success=%d fallback=0"%j) in line and "ready=true" in line, "R3 and internal transfer")
            else:
                check("health=shared jit=true cpu=active bloom=2 attached=true R3=false" in line, "compatibility")
        if name == "zh3":
            check("MP name=MultiplayerMainScreen controls=true locale=zh chinese=true" in t, "Chinese multiplayer screen")
            check(t.count("resources=62 defer=true animation=false") == 3 and t.count("migration_received") == 2, "handoff")
        else:
            check(t.count("resources=127 defer=false animation=true") == 3 and "PASS trip" in t, "prefetch")
    case = get("caves-incident")
    check(case["state"].startswith("open") and not live["attempts"]["zh2"]["pass"] and live["attempts"]["zh2"]["dumps"] == 1, "failed run must be retained")
    check(case["fault"] == "0xc0000005" and case["shard"] == "Caves" and case["client_started"] is False, "incident")
    check(all(x["firewall"] == "removed" for x in live["attempts"].values()), "firewall teardown")
    summary = folder / "SHA256SUMS.txt"
    if summary.is_file():
        entries = [v.split("  ",1) for v in summary.read_text(encoding="utf-8-sig").splitlines() if v]
        manifest = {name: h for h,name in entries}
        local = files(folder)
        local.pop("SHA256SUMS.txt",None)
        check(len(entries) == len(manifest) and local == manifest, "complete delivery checksums")
    print("Verified 3 packages, %d source files, 46 mod files, input regression and two complete round trips."%len(source))
    print("Open incident retained: Caves exited during GlobalInit on an additional start. No release approval implied.")


if __name__ == "__main__":
    main()
