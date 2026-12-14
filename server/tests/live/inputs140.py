"""Reconstruct the measured server modmain.lua text. Never launch the game."""
import argparse
import hashlib
from pathlib import Path
from render import lua, checked

EXPECTED = {
    "mixed20": "b88f396470bbd52dc393f136acedfc806be65ab5811a5614ab4c07814d996197",
    "mixed45": "455c98833a3962237991893533a72f671e7b7acb49100d98d06176463f624ade",
    "longnight": "7c0bd0f2c31117019654315e16fcb2e94ae7b8ffe062447e96bafd956b0bafa3",
    "motion140": "4455f027243de1e609e94dff03ef0f7eadee0e1b8dade3987bcc15efa94feb8b",
    "contact140": "448a6d7c7f59e07236560103ad7e272ee5ac1866ca05b9a24f82a525cdd92674",
}


def mixed(directory, long_run):
    spawn = checked(directory / "spawn1504.lua", "7dc41d064fd7eb1886f4ddf667d3c473915995ee")
    check = checked(directory / "check1504.lua", "1c9850d547c9f7d23bab37ff4f4bbebe95da6f96")
    spawn = spawn[spawn.index("math.randomseed(2026)"):spawn.index("-- Keep day phase")]
    spawn = spawn.replace("if e then\n      e.Transform:SetPosition",
                          "if e then\n      e.entity:SetCanSleep(false)\n      e.Transform:SetPosition")
    timer = "local begin_reading,end_reading=function() end,function() end"
    case = lua("arena").replace("--[[CLOCK]]", timer)
    case = case.replace("--[[CHECK]]", check).replace("--[[RINGS]]", spawn)
    if long_run:
        case = case.replace("TEST.After(1,function()", "TEST.After(31,function()")
        case = case.replace("elapsed>=20", "elapsed>=45").replace("elapsed<21.1", "elapsed<46.1")
        case = case.replace("local function update(dt)", "local next_audit=10\nlocal function update(dt)")
        finish = "    if elapsed>=45 then finish() end"
        case = case.replace(finish, lua("long60").replace("next_audit<60", "next_audit<45") + "\n" + finish)
        case = case.replace("    previous=v", lua("keepbusy") + "\n    previous=v")
    case = case.replace("local map=TheWorld.Map", lua("diagnose140") + "\nlocal map=TheWorld.Map")
    case = case.replace("        begin_reading()", "        read_stats(0)\n        begin_reading()")
    return case.replace("    end_reading()", "    end_reading()\n    read_stats(1)")


def make(name, stress=None):
    if name.startswith("mixed"):
        if stress is None:
            raise ValueError("Specify --stress with the two matching public scripts")
        case = mixed(stress, name == "mixed45")
    else:
        case = lua(name)
    text = lua("replay_fixture").replace("--[[CASE]]", case)
    return text.replace("\n", "\r\n").encode("utf8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stress", type=Path)
    args = parser.parse_args()
    for case, expected in EXPECTED.items():
        if case.startswith("mixed") and not args.stress:
            print("Skipped", case, "without --stress")
            continue
        actual = hashlib.sha256(make(case, args.stress)).hexdigest()
        if actual != expected:
            raise SystemExit("Mismatch for " + case + " " + actual)
        print(case, actual)

