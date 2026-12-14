"""Reconstruct the controlled local test input with the per-run port normalized to zero."""
import hashlib
from pathlib import Path

BASE = Path(__file__).resolve().parent
EXPECTED = {
    "dynamic": "834467c70e2c93b419fa53f746a7efaec28908d80ec9849339746a2eccfedb37",
    "crowd": "bdb5147ef7e5862cf148f6265538f058a34f31f7b2978a894c933a8af68a0711",
    "both": "ada75eb27b994343a3e3e2a6ada8c29ac4db41b0e2cbdc1f425d7b3d47d320c9",
}
NO_CROWD = "97c3c830576d89065b41821edf38bbd63569d0aaf6b4b6402877923e23a40a1b"
CROWD = "62fc5c5739ad01704a7422d9971ffea0e9e042dd1e06333b459a468e778144be"


def lua(name):
    return (BASE / (name + ".lua")).read_text("utf8")


def inputs(name):
    source = lua("session")
    packed = name == "crowd"
    if not packed:
        source = source.replace("local G=GLOBAL", "local G=GLOBAL\n" + lua("memory150"))
        source = source.replace('status("MENU_READY")', 'status("MENU_READY") flmemory("menu")')
        source = source.replace('status("PLAYING")', 'status("PLAYING") flmemory("ingame")')
        if name == "both":
            source = source.replace('"count_memory"', 'phase=="later" and "census_later" or "count_memory"')
    source = source.replace("--TESTCODE", lua("packed150" if packed else "groupdiag150"))
    raw_server = lua("crowd_big" if packed else "crowd_none")
    server = " ".join(s.strip() for s in raw_server.splitlines() if not s.strip().startswith("--"))
    return source, server


if __name__ == "__main__":
    for name, h in EXPECTED.items():
        src, command = inputs(name)
        for text, ref in [(src, h), (command, CROWD if name == "crowd" else NO_CROWD)]:
            actual = hashlib.sha256(text.encode("utf8")).hexdigest()
            if actual != ref:
                raise SystemExit("Mismatch for " + name + " " + actual)
            print(name, actual)

