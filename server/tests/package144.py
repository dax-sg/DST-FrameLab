"""Offline test of a trusted, staged Win64 build and ordinary VM.

Check its layout, modinfo, client opt-out and package.loadlib entry. Without
a real host the native entry must return no result. No patch is installed.
"""
import argparse
import ctypes as ct
import hashlib
import json
import os
from pathlib import Path
import zipfile

from bench144 import bind, P, S, I

ROOT = Path(__file__).resolve().parents[1]
DLL = "FrameLabWorld.dll"
NAME = "FrameLab/"
STAGE = ROOT.parent / "out/stage/mods/FrameLab"


def read_package(stage, archive=None):
    base = stage.resolve(strict=True)
    payload = {}
    for f in sorted(base.rglob("*")):
        if f.is_file():
            if not f.resolve().is_relative_to(base):
                raise RuntimeError("File outside stage")
            payload[NAME+f.relative_to(base).as_posix()] = f.read_bytes()
    sources = {name: ROOT / "localmod" / "FrameLab" / name
               for name in ("modinfo.lua", "modmain.lua", "plugin_main.lua", "framelab_runtime.lua", "modicon.xml", "modicon.tex", "plugin.json")}
    sources["NOTICE.txt"] = ROOT / "localmod" / "NOTICE.txt"
    sources["framelab_health.lua"] = ROOT.parent / "loading/scripts/framelab_health.lua"
    sources["framelab_startup.lua"] = ROOT.parent / "loading/scripts/framelab_startup.lua"
    sources["framelab_population.lua"] = ROOT/"localmod/FrameLab/framelab_population.lua"
    sources["framelab_world.lua"] = ROOT.parent / "loading/scripts/framelab_world.lua"
    sources.update({"licenses/"+file.name:file for file in (ROOT / "licenses").glob("*.txt")})
    sources["licenses/miniz.txt"] = ROOT.parent / "loading/third_party/miniz/LICENSE"
    sources["licenses/libdeflate.txt"] = ROOT.parent / "loading/third_party/libdeflate/COPYING"
    if set(payload) != {NAME+key for key in (*sources, DLL)}:
        raise RuntimeError("Unexpected staged file list")
    for name, original in sources.items():
        if payload[NAME+name] != original.read_bytes():
            raise RuntimeError("Staged text differs from source: "+name)
    if not payload[NAME+DLL].startswith(b"MZ"):
        raise RuntimeError("Missing native module")
    if archive:
        with zipfile.ZipFile(archive) as z:
            names = [i.filename for i in z.infolist() if not i.is_dir()]
            if len(names) != len(set(names)) or z.testzip():
                raise RuntimeError("Duplicate archive members or bad CRC")
            prefix = "mods/" if "mods/"+NAME+DLL in names else ""
            staged = {k[len(prefix):]:z.read(k) for k in names if k.startswith(prefix+NAME)}
            if staged != payload:
                raise RuntimeError("Archived FrameLab tree differs from the staged build")
    return payload


def verify(args):
    out = args.output.resolve()
    vm = ct.CDLL(str(args.vm.resolve()))
    libs = bind(vm, "luaL_openlibs", None, P)
    load = bind(vm, "luaL_loadbuffer", I, P, S, ct.c_size_t, S)
    call = bind(vm, "lua_pcall", I, P, I, I, I)
    error = bind(vm, "lua_tolstring", S, P, I, P)
    close = bind(vm, "lua_close", None, P)
    payload = read_package(args.stage, args.archive)
    entry = payload[NAME+"framelab_runtime.lua"]
    if entry.count(b"v=1.12.0 mod=1") != 2 or b"candidate=" in entry:
        raise RuntimeError("Expected both release diagnostics")
    cfg = json.loads(payload[NAME+"plugin.json"])
    if cfg["id"] != "framelab.windows.world" or cfg["lua"]["entry"] != "plugin_main.lua":
        raise RuntimeError("Wrong module")
    out.mkdir(parents=True, exist_ok=False)
    dll = payload[NAME+DLL]
    (out / DLL).write_bytes(dll)
    here = Path.cwd()
    L = bind(vm, "luaL_newstate", P)()
    if not L:
        raise RuntimeError("VM creation failed")
    try:
        os.chdir(out)
        libs(L)

        def run(data, name):
            if load(L, data, len(data), name.encode("ascii")) or call(L, 0, 0, 0):
                raise RuntimeError(name + ": " + error(L, -1, None).decode("utf8", errors="replace"))

        run(payload[NAME+"modinfo.lua"], "modinfo.lua")
        run(b"""assert(version=="1.12.0" and server_only_mod and not client_only_mod)
assert(not all_clients_require_mod and dst_compatible)
GLOBAL=_G
local f,err=package.loadlib("./FrameLabWorld.dll","luaopen_framelab_dst")
assert(type(f)=="function",err)
local loading,why=package.loadlib("./FrameLabWorld.dll","luaopen_framelab_loading")
assert(type(loading)=="function",why)
local prewarm,reason=package.loadlib("./FrameLabWorld.dll","luaopen_framelab_prewarm")
assert(type(prewarm)=="function",reason)
assert(icon=="modicon.tex" and icon_atlas=="modicon.xml")
assert(select("#",f(false))==0,"unexpected standalone activation")
assert(not FrameLabSnapshot and not c_framelab)
""", "host_check")
        run(b"function fentry(...)\n" + payload[NAME+"plugin_main.lua"] + b"\nend", "plugin_main.lua")
        run(b"""local ctx={is_client=true,has_luajit=true,is_windows=true}
package.loadlib=function()error("loader called for client/worldgen")end
fentry(ctx)
ctx.is_client=false
WORLDGEN_MAIN=true
fentry(ctx)
assert(not FrameLabSnapshot and not c_framelab)
""", "rejection")
    finally:
        close(L)
        os.chdir(here)
    print("PASS FrameLab 1.12.0", len(payload), "staged members, modinfo, native entry, client and worldgen opt-out")
    print("Runtime DLL SHA-256", hashlib.sha256(dll).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=Path, default=STAGE, help="Path to the staged FrameLab mod")
    parser.add_argument("--archive", type=Path, help="Also compare a local runtime ZIP against the stage")
    for flag in ("vm", "output"):
        parser.add_argument("--"+flag, type=Path, required=True)
    verify(parser.parse_args())
