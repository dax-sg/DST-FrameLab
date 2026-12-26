"""Offline audit of the P16.2 delivery. No game, Steam or network access."""
import hashlib
import json
from pathlib import Path
import sys
import zipfile

def require(ok, message):
    if not ok:
        raise ValueError(message)

def digest(buf):
    return hashlib.sha256(buf).hexdigest()

def main(root):
    src = Path(__file__).resolve().parents[1]
    read = lambda name: json.loads((root/name).read_text(encoding="utf-8-sig"))
    for folder, manifest in ((src, "source-files.json"), (root.parent/"01-本地模组", "mod-files.json")):
        require(folder.is_dir(), str(folder))
        entries = read(manifest)
        for key, sha in entries.items():
            f = folder/key
            require(folder in f.resolve().parents and digest(f.read_bytes()) == sha, key)
        if manifest == "mod-files.json":
            require(len(entries) == 46 and sum(f.endswith(".dll") for f in entries) == 2, "runtime layout")
            require({p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()} == set(entries), "extra runtime files")
    mods = root.parent/"01-本地模组"
    client = (mods/"FrameLabClient/FrameLabClient.dll").read_bytes()
    script = (src/"loading/scripts/fastjump.lua").read_bytes()
    require(script in client and b"local function source_live" in script, "embedded jump")
    names = ("foundation tables input_hud snapshot tasks_and_mods loader_hooks teardown_guards entities "
             "world callbacks_metrics transaction migration debug module_reload configuration map_reader dispatch")
    pieces = b"".join((src/"loading/scripts/jump"/(x + ".inc")).read_bytes() for x in names.split())
    require(pieces == script, "jump sources")
    for role in ("FrameLab", "FrameLabClient"):
        code = (mods/role/"framelab_runtime.lua").read_text(encoding="utf-8-sig")
        require("81603" in code and "native-interface" in code, role)
        require(("local function finish(cmd)" in code) == (role == "FrameLab"), "server pair guard")
    build = read("rebuild.json")
    require(build["clean_builds_match"] and build["runtime"] == entries and build["counts"] == [28,28], "rebuild")
    src_hashes = read("source-files.json")
    require(all(src_hashes.get(k) == v for k,v in build["sources"].items()), "built sources")
    resources = read("P16.2-test.json")["resources"]
    require({k: len(v) for k, v in resources.items()} == {"Client": 3, "Master": 2, "Caves": 1}
            and all(row["revision"] == 81603 for group in resources.values() for row in group),
            "runtime revision")
    cases = read("regressions.json")["groups"]
    require({row["name"] for row in cases} == {"jump","pair","population","popclock","clientcpu","servercpu","storm"}
            and all(row["before"] != 0 and row["after"] == 0 for row in cases), "focused regression cases")
    scan = read("lua-static.json")
    require(scan["files"] == 17 and not scan["warnings"] and not scan["syntax_errors"], "Lua scan")
    upgrade=read("upgrade.json")
    require(all(row["values"] == (82 if row["role"]=="client" else 18) and row["files"] == 23 for row in upgrade)
            and len(upgrade) == 4 and {(r["role"], r["jit"]) for r in upgrade}
            == {(role, jit) for role in ("client", "server") for jit in (True, False)}, "upgrade")
    scope = (root/"vstart.log").read_text("utf-8")
    require(scope.count("local pair PASS\t17") == 2 and "population OK" in scope, "pair and population")
    packages = read("packages.json")
    require(len(packages) == 3 and {p["role"] for p in packages} == {"client","server","source"}, "packages")
    for item in packages:
        f = root.parent/"03-压缩包"/item["file"]
        require(digest(f.read_bytes()) == item["sha256"], item["role"])
        with zipfile.ZipFile(f) as z:
            role = item["role"]
            prefix = {"client": "FrameLabClient", "server": "FrameLab", "source": src.name}[role]
            expected = ({prefix+"/"+k: v for k, v in src_hashes.items()} if role == "source" else
                        {k: v for k, v in entries.items() if k.startswith(prefix+"/")})
            require(z.testzip() is None and len(z.infolist()) == item["files"] == len(expected), "archive")
            require({entry.filename: digest(z.read(entry)) for entry in z.infolist()} == expected, "archive members")
    report = read("P16.2-test.json")
    require(report["runtime_files"] == entries, "test build")
    require(report["client"]["game"] == 768736 and report["client"]["early"] == 1, "host")
    rows = report["samples"]
    require([r["dest"] for r in rows] == ["forest","cave","forest"], "travel")
    for i, row in enumerate(rows):
        require(row["success"] == i and row["phase"] == "idle" and not row["fallback"], "migration")
        require(row["ready"] and row["health"] == "ok" and row["skip"] == row["physics"] == 0, "physics")
        require(not row["disabled"] and row["host"] == "3.7.0", "profile")
        require(row["owner"] == "r3" and row["joint"] and row["saved"] > 0 and row["tween"] > 0, "R3")
    require(any("pages=7 " in line for line in report["panel"]), "panel")
    require(report["dense_server"] and all(r["valid"] and r["bad"] == r["skip"] == r["physics"] == 0
                                          for r in report["dense_server"]), "dense checks")
    data = read("shutdown-and-compat.json")
    require(set(data) == {"P16.2", "seed"}, "session set")
    for tag, obs in data.items():
        require(obs["firewall"] == "removed", tag)
        for shard in ("Master", "Caves"):
            require(obs["shards"][shard]["clean"] and obs["shards"][shard]["lua_closed"] > 0, shard)
        for name, result in obs["exit"].items():
            require(result["code"] == 0 and not result["forced"] and not result["focus"], name)
    require(data["P16.2"]["save"] == report["save_hashes"] == read("world-generation.json")["snapshots"], "save")
    require(data["P16.2"]["files"] == entries, "loaded files")
    require(set(data["P16.2"]["images"]) == {"Client","Master","Caves"}, "images")
    preflight = read("preflight.json")
    require(preflight["luajit2"]["version"] == "3.7.0" and preflight["workshop_tween"]["version"] == "0.1.14", "host versions")
    for name, images in data["P16.2"]["images"].items():
        lib = "FrameLabClient/FrameLabClient.dll" if name == "Client" else "FrameLab/FrameLabWorld.dll"
        require(images["lua51ds.dll"]["sha"] == preflight["luajit2"]["standard_vm"]
                and images["injector.dll"]["sha"] == preflight["luajit2"]["injector"], name+" VM")
        if name == "Client":
            require(images["dst_animation_tween.dll"]["sha"] == preflight["workshop_tween"]["dll"], "Tween")
        require(all(i["isolated"] for i in images.values()), name)
        require(images[lib.split("/")[1].lower()]["sha"] == entries[lib], name+" DLL")
    isolation = read("isolation.json")
    require(isolation["sessions"] == 2 and isolation["rules"] == 6, "session scope")
    for key in ("remaining_rule_names", "remaining_app_filters", "remaining_processes"):
        require(isolation[key] == 0, key)
    require(isolation["formal_monitored_paths_unchanged"], "formal files")
    for name in ("client-tests", "server-tests"):
        require("Physics precision: 11232 cases, 0 differences" in (root/(name+".log")).read_text("utf-8"), name)
    for name in ("paired","build"):
        require("100% tests passed out of 28" in (root/(name+".log")).read_text("utf-8"), name)
    require(len(read("suite.json")) == 26, "lua")
    saves = (root/"fullsaves.log").read_text("utf-8")
    require(all("jump "+mode+" 113 checks" in saves for mode in ("on","off")), "jump")
    require("PASS: normal, 650000 cells" in saves, "fixture")
    angle = (root/"angle.log").read_text("utf-8")
    require(angle.count("R3 offscreen comparison OK") == 5 and angle.count("diffBytes=0 peak=0") ==
            angle.count("diffBytes=") >= 50, "ANGLE")
    print("PASS P16.2 | 81603 | startup, travel, ownership, physics, shutdown, build and packages")

if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(strict=True))
