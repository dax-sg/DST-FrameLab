"""Build the Windows server mod and package explicit file lists. No installation."""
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
VERSION = "1.4.3"
BUILD = "765779"
NAME = "FrameLab"
DLL = "FrameLabWorld.dll"
SOURCE = f"FrameLab-Mods-{VERSION}/"
LICENSES = ("DontStarveLuaJIT2", "StarveJIT", "LuaJIT", "Zig", "Bullet")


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
    check(cfg["id"] == "framelab.windows.world" and cfg["lua"]["entry"] == "plugin_main.lua", "entry")
    lua = files[f"{NAME}/plugin_main.lua"]
    info = files[f"{NAME}/modinfo.lua"]
    check(DLL.encode() in lua and ("v=" + VERSION).encode() in lua, "DLL/version")
    check(b"server_only_mod = true" in info and f'version = "{VERSION}"'.encode() in info, "modinfo")
    data = files[f"{NAME}/{DLL}"]
    pe = int.from_bytes(data[0x3C:0x40], "little")
    check(data[:2] == b"MZ" and data[pe:pe+6] == b"PE\0\0\x64\x86", "Windows x64 required")
    check(b"luaopen_framelab_dst_765779\0" in data, "native entry")
    return files


def sources():
    files = {}
    for glob in ("src/*.h", "src/*.c", "src/*.inc", "src/lj/*.h", "licenses/*.txt",
                 "localmod/NOTICE.txt", "localmod/FrameLab/*.lua", "localmod/FrameLab/*.json",
                 "tools/local_mod_pack.py", "tests/brain140.lua", "*.md", "BUILD.txt", "test.ps1", "tests/*.c",
                 "tests/*.inc", "tests/live/*.lua", "tests/live/*.md", "tests/live/*.py",
                 "results/verification.json", "results/verification-1.4.2.json", "results/verification-1.4.1.json", "results/verification-1.4.0.json", "tests/stability117.inc", "tests/stability124.inc", "tests/live/stability117.lua"):
        for p in ROOT.glob(glob):
            if p.name in ("bin64_entry.c", "single_entry.inc"):
                continue
            check(p.is_file() and p.resolve().is_relative_to(ROOT), str(p))
            files[SOURCE + p.relative_to(ROOT).as_posix()] = p.read_bytes()
    for path in ("src/client_order.inc", "tests/order130.inc", "tests/matchmatrix.c",
                 "tests/live/duplicate.lua", "tests/live/ties.lua", "src/tree.inc","src/treepairs.inc","licenses/Bullet.txt","tests/brain140.c",
                 "tests/brain140.lua","tests/treepairs140.inc","tests/group140.inc","BUILD.txt", "test.ps1", "tests/physics114.c", "tests/packet114.c",
                 "tests/upstream.inc", "tests/unit.c", "tests/spatial130.inc", "src/tag_index.inc",
                 "src/registered.inc", "src/arena.c", "src/framelab.c", "README.md", "模组版说明.md",
                 "模组版优化对照.md", "兼容性核对.md", "results/verification.json", "results/verification-1.4.2.json", "results/verification-1.4.1.json", "results/verification-1.4.0.json", "tests/stability117.inc", "tests/stability124.inc", "tests/live/stability117.lua"):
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
    world = archive("WorldMod", content)
    if runtime_only:
        return
    source_files = sources()
    report = json.loads(source_files[SOURCE + "results/verification.json"])
    if (report["release"]["dll_sha256"] != digest(content[f"{NAME}/{DLL}"]) or
            report["release"]["zip_sha256"] != digest(world.read_bytes())):
        print("Local rebuild differs from the tested release. Verification applies only to the recorded files.")
    code = archive("WorldMod-Source", source_files)
    manifest = OUT / "SHA256SUMS.txt"
    check(manifest.resolve().parent == OUT and not manifest.is_symlink(), "manifest path")
    manifest.write_text("".join(f"{digest(p.read_bytes())}  {p.name}\n" for p in (world, code)),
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
