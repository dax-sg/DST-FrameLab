"""Build FrameLab on Windows x64 and package only the installed runtime files."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parent
RELEASE = ROOT / "docs" / "release-1150-1120"
PROJECTS = {
    "client": ("FrameLabClient", "FrameLabClient.dll", "ClientMod"),
    "server": ("FrameLab", "FrameLabWorld.dll", "WorldMod"),
}
COMMON = {"modinfo.lua", "modmain.lua", "plugin_main.lua", "plugin.json", "NOTICE.txt",
          "modicon.tex", "modicon.xml", "framelab_world.lua", "framelab_runtime.lua", "framelab_health.lua", "framelab_startup.lua"}
LICENSES = {"DontStarveLuaJIT2", "libcxx", "libcxxabi", "libdeflate", "libunwind",
            "LuaJIT", "miniz", "StarveJIT", "Zig"}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_mod(stage, role):
    folder, dll, _ = PROJECTS[role]
    root = stage / folder
    licenses = LICENSES | ({"minhook"} if role == "client" else {"Bullet"})
    names = COMMON | {dll} | {f"licenses/{name}.txt" for name in licenses}
    if role == "client":
        names.add("framelab_panel.lua")
    else:
        names.add("framelab_population.lua")
    actual = {f.relative_to(root).as_posix() for f in root.rglob("*") if f.is_file()}
    if actual != names:
        raise ValueError(f"Unexpected install layout in {folder}: {sorted(actual ^ names)}")
    files = {}
    for name in sorted(names):
        file = root / name
        if not file.is_file() or file.resolve() != file or file.stat().st_size == 0:
            raise ValueError(f"Expected a regular, nonempty file: {file}")
        files[f"{folder}/{name}"] = file.read_bytes()
    info = files[f"{folder}/modinfo.lua"]
    if info != (ROOT / role / "localmod" / folder / "modinfo.lua").read_bytes():
        raise ValueError(f"Stale modinfo.lua in {folder}. Use a clean build directory.")
    version = re.search(rb'(?m)^version\s*=\s*"(\d+\.\d+\.\d+)"', info)
    if not version:
        raise ValueError(f"Missing version in {folder}")
    return version[1].decode("ascii"), files


def pack(files):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as archive:
        for name, data in sorted(files.items()):
            item = zipfile.ZipInfo(name, (2026, 12, 27, 0, 0, 0))
            item.create_system = 0
            item.external_attr = 0x20
            archive.writestr(item, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(buf) as check:
        if check.namelist() != sorted(files) or any(check.read(n) != b for n, b in files.items()):
            raise ValueError("Runtime ZIP did not round-trip")
    return buf.getvalue()


def build(args):
    zig = shutil.which(args.zig)
    pwsh = shutil.which("pwsh")
    if not zig or not pwsh:
        raise SystemExit("Add PowerShell 7 and Zig to PATH or specify --zig for Zig.")
    command = [pwsh, "-NoProfile", "-NonInteractive", "-File", str(ROOT / "build.ps1"),
               "-Zig", str(Path(zig).resolve()), "-BuildDir", str(args.build_dir.resolve()),
               "-Jobs", str(args.jobs)]
    if args.run_tests:
        command.append("-RunTests")
    subprocess.run(command, cwd=ROOT, check=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--target", choices=("all", *PROJECTS), default="all",
                    help="Select release packages. CMake builds both shared targets.")
    ap.add_argument("--zig", default=os.environ.get("FL_ZIG") or "zig")
    ap.add_argument("--jobs", type=int, default=5)
    ap.add_argument("--build-dir", type=Path, default=ROOT / "out")
    ap.add_argument("--dist", type=Path, default=ROOT / "dist")
    ap.add_argument("--run-tests", action="store_true", help="Run CTest before install")
    ap.add_argument("--verify", action="store_true", help="Match the published SHA-256 manifests")
    args = ap.parse_args()
    if sys.platform != "win32" or sys.maxsize < 2**32 or sys.version_info < (3, 10):
        ap.error("Requires 64-bit Python 3.10+ on Windows")
    if not 1 <= args.jobs <= 64:
        ap.error("--jobs must be between 1 and 64")
    build(args)
    stage = args.build_dir.resolve() / "stage" / "mods"
    selected = list(PROJECTS) if args.target == "all" else [args.target]
    archives, versions, combined = {}, {}, {}
    for role in selected:
        version, files = read_mod(stage, role)
        versions[role] = version
        if args.verify:
            manifest = json.loads((RELEASE / "files.json").read_text(encoding="utf-8"))
            expected = manifest["mods"][role]["files"]
            actual = {name: sha(data) for name, data in files.items()}
            if actual != expected:
                diff = [k for k in actual.keys() | expected.keys() if actual.get(k) != expected.get(k)]
                raise ValueError(f"Runtime differs from the published build: {sorted(diff)}")
        archives[f"FrameLab-{PROJECTS[role][2]}-768999-v{version}.zip"] = pack(files)
        combined.update(files)
    if args.target == "all":
        name = f"FrameLab-Win64-768999-World{versions['server']}-Client{versions['client']}.zip"
        archives[name] = pack(combined)
    hashes = {name: sha(data) for name, data in sorted(archives.items())}
    if args.verify:
        sums = (RELEASE / "SHA256SUMS.txt").read_text(encoding="ascii").splitlines()
        expected = {name: value for value, name in (line.split("  ", 1) for line in sums)}
        if any(expected.get(name) != value for name, value in hashes.items()):
            raise ValueError("ZIP digest differs. Check the release version and zlib toolchain.")
    text = "".join(f"{value}  {name}\n" for name, value in hashes.items())
    manifest_name = "SHA256SUMS.txt" if args.target == "all" else f"SHA256SUMS-{args.target}.txt"
    archives[manifest_name] = text.encode("ascii")
    output = args.dist.resolve()
    output.mkdir(parents=True, exist_ok=True)
    for name, data in archives.items():
        target = output / name
        if target.resolve() != target or target.is_symlink() or (target.exists() and target.stat().st_nlink > 1):
            raise ValueError(f"Refusing linked output: {target}")
        target.write_bytes(data)
    print(text, end="")


if __name__ == "__main__":
    main()
