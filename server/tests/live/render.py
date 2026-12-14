"""Reconstruct the measured Lua input, without installing or running a mod."""
import argparse
import hashlib
from pathlib import Path
BASE = Path(__file__).resolve().parent


def lua(name):
    return (BASE / (name + ".lua")).read_text("utf8")


def checked(path, object_id):
    src = path.read_text("utf8").encode("utf8")
    if hashlib.sha1(b"blob " + str(len(src)).encode("ascii") + b"\0" + src).hexdigest() != object_id:
        raise ValueError("Stress script version differs: " + path.name)
    return src.decode("utf8")


def mixed(stress):
    rings = checked(stress / "spawn1504.lua", "7dc41d064fd7eb1886f4ddf667d3c473915995ee")
    census = checked(stress / "check1504.lua", "1c9850d547c9f7d23bab37ff4f4bbebe95da6f96")
    rings = rings[rings.index("math.randomseed(2026)"):rings.index("-- Keep day phase")]
    rings = rings.replace("if e then\n      e.Transform:SetPosition",
                          "if e then\n      e.entity:SetCanSleep(false)\n      e.Transform:SetPosition")
    timer = lua("observe").replace("Spider1000Trial", "Mixed1504Trial")
    case = lua("arena").replace("--[[CLOCK]]", timer).replace("--[[CHECK]]", census).replace("--[[RINGS]]", rings)
    return (case.replace("local map=TheWorld.Map", lua("diagnose") + "\nlocal map=TheWorld.Map")
            .replace("        begin_reading()", "        read_stats(0)\n        begin_reading()")
            .replace("    end_reading()", "    end_reading()\n    read_stats(1)"))


def render(name, stress=None):
    if name in ("mixed", "settled", "minute", "held"):
        if stress is None:
            raise ValueError("Pass --stress with the directory of the two public scripts.")
        case = mixed(stress)
        if name=="settled":
            case = case.replace("TEST.After(1,function()", "TEST.After(31,function()")
        if name in ("minute", "held"):
            case=case.replace("elapsed>=20","elapsed>=60").replace("elapsed<21.1","elapsed<61.1")
            case=case.replace("local function update(dt)","local next_audit=10"+chr(10)+"local function update(dt)")
            case=case.replace("    if elapsed>=60 then finish() end",lua("long60")+chr(10)+"    if elapsed>=60 then finish() end")
        if name=="held":
            case=case.replace('    previous=v',lua("keepbusy")+chr(10)+'    previous=v')
    elif name == "full":
        case = lua("monitor") + "\n" + lua("full")
        for part in ("spatial", "index", "equivalence"):
            case = case.replace("--[[" + part.upper() + "]]", lua(part))
    else:
        case = lua(name)
    # The Windows lab controller wrote text with native CRLF newlines.
    return lua("replay_fixture").replace("--[[CASE]]", case).replace("\n", "\r\n").encode("utf8")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("case", choices=("full", "samples", "mixed", "settled", "minute", "held", "index", "spatial", "equivalence"))
    cli.add_argument("--stress", type=Path)
    cli.add_argument("--write", action="store_true", help="Write only to build/fixture under this source tree.")
    args = cli.parse_args()
    data = render(args.case, args.stress)
    print(args.case, hashlib.sha256(data).hexdigest())
    if args.write:
        out = BASE.parents[1] / "build" / "fixture"
        target = out / (args.case + ".lua")
        if not target.resolve().is_relative_to(BASE.parents[1]):
            raise ValueError("Output path outside the source tree")
        out.mkdir(parents=True, exist_ok=True)
        with target.open("xb") as stream:
            stream.write(data)
