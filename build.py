"""Build both FrameLab mods with their own packagers and join the two runtime archives."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile


ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "dist"
TARGETS = {"client": ("FrameLabClient", "FrameLabClient.dll"),
           "server": ("FrameLab", "FrameLabWorld.dll")}
BUNDLE = "FrameLab-Win64-765779-World1.4.0-Client1.5.0.zip"
BUNDLE_SHA = "29c0bad4a10b5ea14e43e9fed0b670601a0faa2577f76db19629e63aaf6ffabd"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def pack(target, zig, verify):
    project = ROOT / target
    result = json.loads((project / "results/verification.json").read_text(encoding="utf-8"))["release"]
    subprocess.run([sys.executable, "-B", "tools/local_mod_pack.py", "--build", "--zig", zig],
                   cwd=project, check=True)
    archive = project / "release" / result["zip"]
    binary = archive.read_bytes()
    folder, dll = TARGETS[target]
    with zipfile.ZipFile(io.BytesIO(binary)) as package:
        names = package.namelist()
        if package.testzip() is not None or len(set(names)) != len(names):
            raise ValueError(f"Bad package for {target}")
        if any(not name.startswith(folder + "/") or "\\" in name or ".." in name.split("/")
               for name in names):
            raise ValueError(f"Unexpected entry for {target}")
        files = {name: package.read(name) for name in names}
    if verify:
        if digest(files[f"{folder}/{dll}"]) != result["dll_sha256"]:
            raise ValueError(f"{target}: DLL differs from the tested release")
        if digest(binary) != result["zip_sha256"]:
            raise ValueError(f"{target}: ZIP differs from the tested release")
        print(f"{target}: verified DLL and runtime ZIP", flush=True)
    return files


def join(files, verify):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w") as bundle:
        for name, content in sorted(files.items()):
            entry = zipfile.ZipInfo(name, (2026, 12, 14, 0, 0, 0))
            entry.create_system = 0
            entry.external_attr = 0x20
            bundle.writestr(entry, content, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    data = buffer.getvalue()
    with zipfile.ZipFile(io.BytesIO(data)) as check:
        if check.testzip() is not None or {f: check.read(f) for f in check.namelist()} != files:
            raise ValueError("Bundle verification failed")
    sha = digest(data)
    if verify and sha != BUNDLE_SHA:
        raise ValueError("Combined runtime ZIP differs from the tested release")
    OUTPUT.mkdir(exist_ok=True)
    path = OUTPUT / BUNDLE
    manifest = OUTPUT / "SHA256SUMS.txt"
    if OUTPUT.resolve().parent != ROOT or OUTPUT.is_symlink() or path.is_symlink() or manifest.is_symlink():
        raise ValueError("Unexpected dist path")
    path.write_bytes(data)
    manifest.write_text(f"{sha}  {BUNDLE}\n", encoding="ascii", newline="\n")
    print(f"dist/{BUNDLE}  {sha}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("all", *TARGETS), default="all")
    parser.add_argument("--zig", default="zig", help="Path to zig.exe or command on PATH")
    parser.add_argument("--verify", action="store_true", help="Require the original runtime SHA-256 values")
    args = parser.parse_args()
    if sys.version_info < (3, 10) or sys.platform != "win32":
        parser.error("Windows x64 with Python 3.10+ is required")
    found = shutil.which(args.zig)
    if not found:
        parser.error("Zig missing. Pass --zig followed by the path to zig.exe")
    zig = str(Path(found).resolve())
    targets = TARGETS if args.target == "all" else [args.target]
    files = {}
    for target in targets:
        part = pack(target, zig, args.verify)
        if files.keys() & part.keys():
            raise ValueError("Duplicate file in the runtime bundle")
        files.update(part)
    if args.target == "all":
        join(files, args.verify)


if __name__ == "__main__":
    main()

