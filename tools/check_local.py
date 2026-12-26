"""Audit the two staged Win64 mods. Optional --game uses a private LuaJIT2 test copy."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SHARED = ROOT / "loading"


def require(value, why):
    if not value:
        raise ValueError(why)


def files_in(folder):
    result = {}
    for p in folder.rglob("*"):
        require(p.resolve() == p and not p.lstat().st_file_attributes & 0x400, p)
        if p.is_file():
            result[p.relative_to(folder).as_posix()] = p.read_bytes()
    return result


def verify(root, name, role, dll, archive):
    mod = ROOT / role
    local = mod / "localmod"
    src = files_in(local / name)
    require(not any(k.lower().endswith(".dll") for k in src), "binary in source")
    src["NOTICE.txt"] = (local / "NOTICE.txt").read_bytes()
    for f in ("framelab_health.lua", "framelab_startup.lua", "framelab_world.lua"):
        src[f] = (SHARED / "scripts" / f).read_bytes()
    for p in (mod / "licenses").glob("*.txt"):
        src["licenses/" + p.name] = p.read_bytes()
    libs = {"libdeflate": "COPYING", "miniz": "LICENSE"}
    if role == "client":
        libs["minhook"] = "LICENSE.txt"
    for k, f in libs.items():
        src["licenses/" + k + ".txt"] = (SHARED / "third_party" / k / f).read_bytes()
    data = files_in(root / name)
    require(set(data) == set(src) | {dll}, (name, set(data) ^ (set(src) | {dll})))
    for k, content in src.items():
        require(content == data[k], name + "/" + k)
    spec = json.loads(data["plugin.json"])
    require(spec["lua"]["requires"] == ["vm.luajit"] and spec["lua"]["entry"] == "plugin_main.lua", name)
    binary = data[dll]
    require(binary[:2] == b"MZ", dll)
    pe = struct.unpack_from("<I", binary, 60)[0]
    require(binary[pe:pe+6] == b"PE\0\0\x64\x86" and struct.unpack_from("<H",binary,pe+22)[0] & 0x2000, dll)
    if archive:
        with zipfile.ZipFile(archive) as z:
            require(sorted(z.namelist()) == sorted(name+"/"+k for k in data), archive)
            for k, content in data.items():
                require(z.read(name+"/"+k) == content, k)
    print(name, len(data), "files", dll, hashlib.sha256(binary).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path, help="parent of FrameLab and FrameLabClient")
    parser.add_argument("--client-zip", type=Path)
    parser.add_argument("--server-zip", type=Path)
    parser.add_argument("--game", type=Path, help="isolated DST copy (must include the host)")
    parser.add_argument("--output", type=Path, help="fresh server package-test folder, required with --game")
    parser.add_argument("--luajit", default="luajit.exe")
    args = parser.parse_args()
    root = args.stage.absolute()
    require(root.resolve(strict=True) == root, "use a real directory")
    require({p.name for p in root.iterdir()} == {"FrameLab", "FrameLabClient"}, "unexpected items at stage root")
    for p in root.iterdir():
        require(p.is_dir() and p.resolve() == p and not p.lstat().st_file_attributes & 0x400, p)
    def call(*cmd):
        subprocess.run(cmd, check=True, cwd=ROOT)
    call("cmake", "-P", "tools/compose.cmake")
    verify(root, "FrameLabClient", "client", "FrameLabClient.dll", args.client_zip)
    verify(root, "FrameLab", "server", "FrameLabWorld.dll", args.server_zip)
    if args.game:
        game = args.game.resolve(strict=True)
        host = game / "mods/DontStarveLuaJit2"
        require(args.output and not args.output.exists(), "choose a fresh --output folder")
        output = args.output.absolute()
        require(output.resolve() == output and all(not output.is_relative_to(p) for p in (game, root, ROOT)), output)
        call(sys.executable, "-B", "client/tools/check_assets.py", game)
        for flags in ([], ["-joff"]):
            call(args.luajit, *flags, "client/tests/workshop_package.lua", host/"plugins/package_load.lua",
                 root/"FrameLabClient", root/"FrameLab")
            subprocess.run([args.luajit, *flags, "tests/boot_p6.lua"], cwd=ROOT/"client", check=True)
        call(sys.executable, "-B", "server/tests/package144.py", "--stage", root/"FrameLab",
             "--vm", host/"deps/lua51DS.dll", "--output", output,
             *(["--archive", args.server_zip.absolute()] if args.server_zip else []))


if __name__ == "__main__":
    main()
