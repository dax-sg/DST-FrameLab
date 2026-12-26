"""Read-only integrity and coverage checks for the V8 P17.2 local delivery.

Run from this source tree with the delivery directory as the sole argument.
No game, Steam, private log, or other project tree is required.
"""
from pathlib import Path
import hashlib
import json
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def need(ok, label):
    if not ok:
        raise SystemExit("Verification failed: " + str(label))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def files(root):
    need(root.is_dir() and root == root.resolve(), root)
    result = {}
    for p in root.rglob("*"):
        need(p == p.resolve() and not getattr(p.lstat(), "st_file_attributes", 0) & 1024, p)
        if p.is_file():
            result[p.relative_to(root).as_posix()] = digest(p.read_bytes())
    return result


def check_zip(path, expected):
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        need(len(names) == len(set(names)) and set(names) == set(expected), path.name)
        for item in names:
            need(digest(z.read(item)) == expected[item], item)


def check_evidence(live, off, mods):
    test = live["tests"]
    names = set(live["harvest"]["failed"])
    need(live["harvest"]["id"] == "3609964985" and len(names) == 10, "target")
    need(live["harvest"]["workshop"] == 3019 and live["harvest"]["replica"] == 3018, "inputs")
    for stage in ("dir1", "dirdev", "dircheck", "puboff", "fix1", "fixjoin", "fixtrip"):
        t = test[stage]
        need(t["firewall"] == "removed" and all(
             v["code"] == 0 and not v["forced"] and v["focus"] == 0 for v in t["exit"].values()), stage)
        for name in ("Master", "Caves"):
            s = t["shards"][name]
            h = t["binaries"][name]["framelabworld.dll"]
            need(s["target_active"] and s["world_size"] == "small", (stage, name))
            if stage != "puboff":
                need(s["override"] == test["dir1"]["shards"][name]["override"], "mod settings")
            if stage in ("dir1", "dircheck", "puboff"):
                need(h == live["official_sha256"] and s["revision"] == [81605], "control")
            if stage in ("dir1", "dirdev"):
                need(s["errors"] == sum(s["names"].values()) == 21 and set(s["names"]) == names, stage)
                need(s["prefab_errors"] > 0 and not s["paired"], "error detection")
                if stage == "dirdev":
                    need(s["revision"] == [81703], "previous candidate")
                continue
            need(s["paired"] and s["errors"] == s["prefab_errors"] ==
                 s["tracebacks"] == s["mod_errors"] == 0 and s["prefabs"][1] == 382, stage)
            if stage == "puboff":
                need(not s["fast"] and s["modules"] == [10, 10], "published workaround")
            if stage.startswith("fix"):
                need(h == mods["FrameLab/FrameLabWorld.dll"] and s["revision"] == [81704], "server DLL")
                need(s["fast"] and s["modules"] == [10, 10], "module reuse")
                if stage != "fix1":
                    need(s["world_loaded"] and s["world_seed"] == test["fix1"]["shards"][name]["world_seed"], "reload")
    trip = test["fixtrip"]
    c = trip["client"]
    need(trip["binaries"]["Client"]["framelabclient.dll"] ==
         mods["FrameLabClient/FrameLabClient.dll"], "client DLL")
    need("dst_animation_tween.dll" in trip["binaries"]["Client"] and c["detected"], "client mods")
    need(c["tracebacks"] == c["errors"] == c["prefab_errors"] == c["mod_errors"] == 0, "client errors")
    ev = c["events"]
    need("PASS trip" in ev and not any(s.startswith("FAIL ") for s in ev), "round trip")
    for i, dest in enumerate(("forest", "cave", "forest"), 1):
        need(f"HARVEST n={i} loaded=10 repeat_ok=10 hmr=382 cat=table" in ev, dest)
        samples = [s for s in ev if s.startswith(f"SAMPLE n={i} ")]
        need(len(samples) == 1, dest)
        values = dict(v.split("=", 1) for v in samples[0].split()[1:])
        expected = dict(dest=dest, ready="true", joint="true", r3="3", fallback="0",
                        skip="0", disabled="0", phase="idle", success=str(i-1))
        need(expected.items() <= values.items() and int(values["tween"]) > 0, dest)
    need(len(off["ctest"]) == 31 and "virtual_modules_interpreter" in off["ctest"], "CTest")
    need(not any(off["cc"].values()) and off["game"], "script fixtures")
    need(all(v["physics"] == 11232 and v["queries"] == 10000 and not v["discrepancies"]
             for v in off["native"].values()), "physics and queries")
    for mode in ("jon", "joff"):
        need(off["modules"]["P17.1-" + mode][0] != 0 and
             off["modules"]["P17.2-" + mode] == [0, "PASS virtual module loader\t36\t8496"], mode)
    for folder in ("HarvestRealm", "workshop-3609964985"):
        need(all(f"{folder} {name} loose_miss=1" in off["paths"] for name in names), folder)


def main(folder):
    out = Path(folder).absolute()
    audit = out / "04-核验"
    def read(name):
        return json.loads((audit / (name + ".json")).read_text("utf-8"))
    def tree(entries, prefix):
        return {k: v for k, v in entries.items() if k.startswith(prefix + "/")}
    sums = (out / "SHA256SUMS.txt").read_text("utf-8").splitlines()
    expected = dict(line.split("  ", 1)[::-1] for line in sums)
    actual = files(out)
    actual.pop("SHA256SUMS.txt")
    need(len(sums) == len(expected) and expected == actual, "delivery inventory")
    info = read("candidate")
    need(info["revision"] == 81704 and info["release"] == "hold", "candidate")
    src = files(ROOT)
    need(src == read("source-files"), "source tree")
    mods = files(out / "01-本地模组")
    need(mods == read("mod-files") and len(mods) == 46, "stage")
    for role, dll in (("FrameLabClient", "FrameLabClient.dll"), ("FrameLab", "FrameLabWorld.dll")):
        need([k for k in tree(mods, role) if k.endswith(".dll")] == [role + "/" + dll], role)
        payload = (out / "01-本地模组" / role / dll).read_bytes()
        for name in ("load768513", "modcatalog"):
            code = (ROOT / "loading/scripts" / (name + ".lua")).read_bytes()
            need(code in payload and b"3609964985" not in code, name)
    packages = out / "03-压缩包"
    need(files(packages) == read("packages"), "archives")
    check_zip(packages / "FrameLabClient-1.15.0-P17.2-768999.zip", tree(mods, "FrameLabClient"))
    check_zip(packages / "FrameLab-Server-1.12.0-P17.2-768999.zip", tree(mods, "FrameLab"))
    check_zip(packages / "FrameLab-P17.2-768999-仅源码.zip",
              {info["source_folder"] + "/" + k: v for k, v in src.items()})
    check_evidence(read("live"), read("offline"), mods)
    cleanup = read("cleanup")
    need(cleanup["removed"] and cleanup["firewall_removed"] and cleanup["installed_markers_match"]
         and not cleanup["remaining_owned_processes"], "cleanup")
    print("PASS P17.2 81704", len(src), "source files,", len(mods),
          "mod files, three archives, logs and cleanup. Local only.")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: python -B tools/verify_p172.py DELIVERY")
    main(sys.argv[1])
