"""Off-screen Win64 regression using local, owner-supplied DST and ANGLE inputs.
No game is launched and the temporary shader text is never packaged.
"""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--game", type=Path, required=True, help="DST root, read-only")
    cli.add_argument("--deps", type=Path, required=True, help="LuaJIT2 3.7.0 deps, read-only")
    cli.add_argument("--out", type=Path, required=True, help="Private scratch directory")
    cli.add_argument("--zig", default="zig.exe")
    cli.add_argument("--backend", choices=("vulkan", "d3d11", "both", "stock", "all"), default="both")
    args = cli.parse_args()
    source = Path(__file__).resolve().parent
    base = args.out.resolve()
    for root in (args.game.resolve(), args.deps.resolve()):
        if base == root or root in base.parents:
            cli.error("Use a test folder outside the input directories.")
    base.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="r3-angle-", dir=base) as scratch:
        work = Path(scratch).resolve()
        if work.parent != base:
            raise ValueError("Unexpected scratch path")
        for lib in ("ds_libEGL", "ds_GLESv2", "libEGL", "libGLESv2", "vulkan-1"):
            dll = lib + ".dll"
            src = args.deps / dll
            if not src.is_file():
                src = src.with_suffix(".dll.pkg")
            if not src.is_file() and lib == "vulkan-1":
                continue
            if src.read_bytes()[:2] != b"MZ":
                raise ValueError("Expected a local Win64 library for " + lib)
            shutil.copyfile(src, work / dll)
        path = args.game / "data/databundles/shaders.zip"
        print("Local shader archive SHA-256", hashlib.sha256(path.read_bytes()).hexdigest(), flush=True)
        with zipfile.ZipFile(path) as bundle:
            for i, key in enumerate(("anim", "anim_skinned", "anim_bloom", "anim_bloom_skinned")):
                data = bundle.read("shaders/" + key + ".ksh")
                parts = re.findall(rb"[\x09\x20-\x7f\r\n]{80,}", data)
                if len(parts) != 2:
                    raise ValueError("Unrecognized local shader layout for " + key)
                for j, code in enumerate(parts):
                    (work / f"input{i}{j}.txt").write_bytes(code)
        exe = work / "r3_verify.exe"
        subprocess.run([args.zig, "cc", "-std=c11", "-O2", "-Werror", "-Wall", "-Wextra",
                        "-fno-strict-aliasing", "-ffp-contract=off", "-o", str(exe),
                        str(source / "r3_pixels.c")], cwd=work, check=True, timeout=120)
        modes = ("vulkan", "d3d11") if args.backend in ("both", "all") else (() if args.backend=="stock" else (args.backend,))
        for mode in modes:
            for api in ("es3", "es2"):
                subprocess.run([str(exe), mode, api], cwd=work, check=True, timeout=25)
        if args.backend in ("stock","all"):
            for lib in ("libEGL.dll","libGLESv2.dll"):
                shutil.copyfile(args.game / "bin64" / lib, work / lib)
            subprocess.run([str(exe), "native", "stock"], cwd=work, check=True, timeout=25)


if __name__ == "__main__":
    main()
