"""Build the Windows client mod and package explicit file lists. No installation."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
LOCAL = ROOT / "localmod"
OUT = ROOT / "release"
VERSION = "1.5.3"
BUILD = "765779"
NAME = "FrameLabClient"
DLL = "FrameLabClient.dll"
SOURCE = f"FrameLab-Client-{VERSION}/"
LICENSES = ("DontStarveLuaJIT2", "StarveJIT", "LuaJIT", "Zig")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check(value, reason):
    if not value:
        raise ValueError(reason)


def compile_native(zig):
    build = ROOT / "build" / "localmod"
    build.mkdir(parents=True, exist_ok=True)
    target = build / DLL
    check(target.resolve().is_relative_to(ROOT), "output path")
    check((LOCAL / NAME / DLL).resolve().is_relative_to(ROOT), "module path")
    subprocess.run([zig, "cc", "-std=c11", "-DFL_LOCAL_MOD=1", "-O3",
                    "-fno-strict-aliasing", "-ffp-contract=off", "-Wall", "-Wextra",
                    "-Werror", "-fno-ident", "-shared", "-s", "-o", str(target),
                    "framelab.c", "arena.c"], cwd=ROOT / "src", check=True)
    shutil.copyfile(target, LOCAL / NAME / DLL)


def runtime():
    files = {f"{NAME}/{item}": (LOCAL / NAME / item).read_bytes()
             for item in ("plugin.json", "modinfo.lua", "plugin_main.lua", "modmain.lua", DLL)}
    files[f"{NAME}/NOTICE.txt"] = (LOCAL / "NOTICE.txt").read_bytes()
    for title in LICENSES:
        sub = f"licenses/{title}.txt"
        files[f"{NAME}/{sub}"] = (ROOT / sub).read_bytes()
    cfg = json.loads(files[f"{NAME}/plugin.json"])
    check(cfg["id"] == "framelab.windows.client" and cfg["lua"]["entry"] == "plugin_main.lua", "entry")
    lua = files[f"{NAME}/plugin_main.lua"]
    info = files[f"{NAME}/modinfo.lua"]
    check(DLL.encode() in lua and ("v=" + VERSION).encode() in lua, "DLL/version")
    check(b"client_only_mod = true" in info and f'version = "{VERSION}"'.encode() in info, "modinfo")
    check(b"AnimationBatch" in lua and b'AnimationBatch' in info and b'G.rawset(G,"RegisterPrefabsImpl"' in lua, "animation entry")
    data = files[f"{NAME}/{DLL}"]
    pe = int.from_bytes(data[0x3C:0x40], "little")
    check(data[:2] == b"MZ" and data[pe:pe+6] == b"PE\0\0\x64\x86", "Windows x64 required")
    check(b"luaopen_framelab_dst_765779\0" in data, "native entry")
    return files


def sources():
    files = {}
    required = (
        "src/material.inc", "src/scenery.inc", "src/mesh.inc", "src/mesh_api.inc",
        "src/mesh_compose.inc", "src/mesh_elig.inc", "src/mesh_frame.inc", "src/mesh_geom.inc",
        "src/mesh_shader.inc", "src/mesh_single.inc", "tests/mesh.inc", "tests/scenery.inc",
        "tests/mesh_controller.lua", "tests/matchmatrix.c", "tests/live/duplicate.lua", "tests/live/ties.lua",
        "BUILD.txt", "test.ps1", "README.md", "模组版说明.md", "模组版优化对照.md", "兼容性核对.md",
        "tools/local_mod_pack.py", "tools/check_assets.py", "tests/stability117.inc", "tests/stability124.inc", "tests/live/stability117.lua",
        "src/animation140.inc", "src/animation_files.inc", "src/client.inc", "src/entry.inc",
        "src/registered.inc", "src/arena.c", "src/framelab.c", "src/tag_index.inc",
        "src/bloom130.inc", "src/render130.inc", "src/client_tag.inc", "src/client_order.inc",
        "tests/physics114.c", "tests/packet114.c", "tests/unit.c", "tests/bench_render.c",
        "tests/upstream.inc", "tests/render_fixture.inc", "tests/spatial130.inc", "tests/tag_string.inc",
        "tests/order130.inc", "tests/render130.inc", "tests/animation140.inc", "tests/controller.lua",
        "tests/live/README.md", "tests/live/session.lua", "tests/live/packed.lua", "tests/live/groupmix.lua",
        "tests/live/crowd_big.lua", "tests/live/crowd_none.lua", "tests/live/crowd.lua",
        "tests/live/ab.lua", "tests/live/abtime.lua", "tests/live/groupmixabtime.lua",
        "tests/live/mutate.lua", "tests/live/groupvariants.lua", "tests/live/shadow.lua",
        "tests/live/inputs150.py", "tests/live/memory150.lua", "tests/live/groupdiag150.lua",
        "tests/live/clock150.lua", "tests/live/packed150.lua", "tests/live/memscope150.c",
        "tests/live/flags150.c", "tests/live/residency150.c", "tests/live/sampleclock150.c",
        "tests/live/clock.c", "tests/live/clock.lua", "tests/live/capture.c",
        "tests/live/make_pixel.py", "tests/live/groupfinal.lua", "tests/live/groupfinal.inc",
        "tests/live/groupx.lua", "tests/live/groupblend.lua", "tests/live/make_time.py",
        "results/animation-assets.json", "results/verification.json", "results/verification-1.5.2.json", "results/verification-1.5.1.json", "results/verification-1.5.0.json",
        "localmod/NOTICE.txt", "localmod/FrameLabClient/plugin.json",
        "localmod/FrameLabClient/plugin_main.lua", "localmod/FrameLabClient/modinfo.lua",
        "localmod/FrameLabClient/modmain.lua",
    )
    for sub in (*required, "src/*.h", "src/*.inc", "src/lj/*.h", "licenses/*.txt"):
        for p in ROOT.glob(sub):
            check(p.is_file() and p.resolve().is_relative_to(ROOT) and not p.is_symlink(), str(p))
            files[SOURCE + p.relative_to(ROOT).as_posix()] = p.read_bytes()
    for path in required:
        check(SOURCE + path in files, f"missing {path}")
    return files


def archive(title, files):
    dest = OUT / f"FrameLab-{title}-{BUILD}-v{VERSION}.zip"
    check(dest.resolve().parent == OUT and not dest.is_symlink(), "archive path")
    with zipfile.ZipFile(dest, "w") as z:
        for path, data in sorted(files.items()):
            item = zipfile.ZipInfo(path, (2026, 12, 16, 0, 0, 0))
            item.create_system = 0
            item.external_attr = 0x20
            z.writestr(item, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(dest) as z:
        check(z.testzip() is None and sorted(z.namelist()) == sorted(files), "archive layout")
        check(all(z.read(k) == v for k, v in files.items()), "archive data")
    print(dest.name, len(files), dest.stat().st_size, digest(dest.read_bytes()))
    return dest


def package(runtime_only):
    OUT.mkdir(exist_ok=True)
    check(OUT.resolve().parent == ROOT, "release path")
    content = runtime()
    client_zip = archive("ClientMod", content)
    if runtime_only:
        return
    lua = content[f"{NAME}/plugin_main.lua"]
    check(not any(k in lua for k in (b"QACompare", b"SetFastAnimsEnabled", b"FLProbe", b"QAClock", b"q(81)")), "test variant")
    check(b"FrameLab QA" not in content[f"{NAME}/modinfo.lua"], "diagnostic variant")
    check(b"render=R2" in lua and b"render_preview" not in lua and
          b"SceneryMesh" in content[f"{NAME}/modinfo.lua"], "release renderer")
    source_files = sources()
    report = json.loads(source_files[SOURCE + "results/verification.json"])
    if (report["release"]["dll_sha256"] != digest(content[f"{NAME}/{DLL}"]) or
            report["release"]["zip_sha256"] != digest(client_zip.read_bytes())):
        print("Local rebuild differs from the tested release. Verification applies only to the recorded files.")
    code = archive("ClientMod-Source", source_files)
    manifest = OUT / "SHA256SUMS.txt"
    check(manifest.resolve().parent == OUT and not manifest.is_symlink(), "manifest path")
    manifest.write_text("".join(f"{digest(p.read_bytes())}  {p.name}\n" for p in (client_zip, code)),
                        encoding="ascii", newline="\n")


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("--build", action="store_true")
    cli.add_argument("--runtime-only", action="store_true")
    cli.add_argument("--zig", default="zig")
    args = cli.parse_args()
    if args.build:
        compile_native(args.zig)
    package(args.runtime_only)
