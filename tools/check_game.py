"""Read-only Windows x64 compatibility report. No game launch or modification.

Use --steamapps when the two DST installs are in different Steam libraries.
The optional --out must point to a new file outside the Steam libraries.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
TABLE = ROOT / "profiles"
CLIENT = "dontstarve_steam_x64.exe"
SERVER = "dontstarve_dedicated_server_nullrenderer_x64.exe"


def read(path):
    return path.read_text("utf-8-sig") if path.is_file() else ""


def sha(path):
    if not path.is_file():
        return None
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def library_paths():
    roots = []
    if os.name == "nt":
        import winreg
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
                roots.append(Path(winreg.QueryValueEx(key, "SteamPath")[0]))
        except OSError:
            pass
        roots.append(Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Steam")
    for root in roots:
        yield root / "steamapps"
        for folder in re.findall(r'"path"\s+"([^"]+)"', read(root / "steamapps/libraryfolders.vdf")):
            yield Path(folder.replace("\\\\", "\\")) / "steamapps"


def manifest():
    records = json.loads(read(TABLE / "manifest.json"))
    lines = []
    registered = re.findall(r"^FL_BUILD\((\d+)\)$", read(TABLE / "variants.def"),re.M)
    policies = re.findall(r"^#define FL_CAPS_(\d+) ", read(TABLE / "capabilities.h"),re.M)
    if list(records)!=registered or sorted(policies)!=sorted(registered):
        raise ValueError("variant, capability and manifest indexes disagree")
    keys = None
    seen = set()
    for ver, entry in records.items():
        for row in entry["binaries"]:
            if row["sha256"] in seen or not re.fullmatch("[0-9a-f]{64}",row["sha256"]):
                raise ValueError(f"invalid or ambiguous executable identity for {ver}")
            seen.add(row["sha256"])
            lines.append('FL_IMAGE(%s,%d,%d,"%s")' % (ver, row["role"] == "client", row["size"], row["sha256"]))
        definitions = re.findall(r"^#define (FL_\w+) ", read(TABLE/ver/"layout.h"),re.M)
        if not definitions or len(set(definitions))!=len(definitions) or (keys and set(definitions)!=keys):
            raise ValueError(f"incomplete or duplicate layout fields for {ver}")
        keys = set(definitions)
        if not all(f'"{ver}/{part}"' in read(TABLE/index) for part,index in
                   (("engine.h","select.h"),("physics.h","select.h"),("layout.h","select.h"),("loader.inc","loader.hpp"))):
            raise ValueError(f"unconnected engine profile {ver}")
        for header in ("engine.h", "physics.h", "layout.h", "loader.inc", "mesh_single_1.inc", "scenery_1.inc"):
            if not (TABLE / ver / header).is_file():
                raise ValueError(f"missing {ver}/{header}")
    if lines != [s for s in read(TABLE / "identities.inc").splitlines() if s.startswith("FL_IMAGE(")]:
        raise ValueError("profiles/identities.inc and manifest.json disagree")
    return records


def inspect(records, role, path, version, scripts):
    digest = sha(path)
    size = path.stat().st_size if digest else 0
    match = next((v for v, row in records.items() for b in row["binaries"]
                  if (role == "client") == (b["role"] == "client")
                  and size == b["size"] and digest == b["sha256"]), None)
    scripts_ok = bool(match and scripts in records[match]["scripts_sha256"])
    return dict(role=role, version_txt=version, executable=path.name, sha256=digest,
                profile=match, version_matches=bool(match and match == version),
                scripts_sha256=scripts, scripts_known=scripts_ok,
                eligibility="native-preflight" if match else "public-only" if digest else "missing")


def mod_version(folder):
    m = re.search(r'(?m)^\s*version\s*=\s*["\x27]([^"\x27]+)', read(folder / "modinfo.lua"))
    return m.group(1) if m else None


def preflight(libraries):
    records = manifest()
    rows, warnings = [], []
    def find(relative):
        return next((x / relative for x in libraries if (x / relative).is_dir()), libraries[0] / relative)
    game = find("common/Don't Starve Together")
    dedicated = find("common/Don't Starve Together Dedicated Server")
    jit = find("workshop/content/322330/3444078585")
    bootstrap = sha(jit / "bin64/windows/Winmm.dll")
    for folder, roles in [(game, ("client", "host")), (dedicated, ("dedicated",))]:
        if folder == dedicated and not folder.exists():
            continue
        version = read(folder / "version.txt").strip()
        scripts = sha(folder / "data/databundles/scripts.zip")
        installed = sha(folder / "bin64/Winmm.dll")
        if not installed:
            warnings.append(f"{folder.name}: no local Winmm.dll. Verify the LuaJIT2 bootstrap for this install.")
        elif bootstrap and installed != bootstrap:
            warnings.append(f"{folder.name}: local Winmm.dll differs from the Workshop bootstrap.")
        for name in roles:
            row = inspect(records, name, folder / "bin64" / (CLIENT if name == "client" else SERVER), version, scripts)
            row["bootstrap_sha256"] = installed
            row["bootstrap_matches_workshop"] = bool(bootstrap and installed == bootstrap)
            rows.append(row)
            if not row["profile"]:
                warnings.append(f"{name} executable is missing or unknown. Native features must stay off.")
            elif not row["version_matches"] or not row["scripts_known"]:
                warnings.append(f"{name} metadata or scripts differ. Recheck the script callbacks before release.")
    tween = find("workshop/content/322330/3844633071")
    def dll(folder, stem):
        files = [folder / (stem + ext) for ext in (".dll", ".dll.pkg")]
        return next((sha(p) for p in files if p.is_file()), None)
    runtime = dict(version=mod_version(jit), winmm=rows[0]["bootstrap_sha256"],
                   workshop_winmm=bootstrap,
                   injector=dll(jit, "Injector"), standard_vm=dll(jit / "deps", "lua51DS"),
                   core_vm=dll(jit / "plugins/plugin_core_vm", "plugin_core_vm"), metadata={})
    for role in ("client", "server"):
        for prefix in ("", "plugin_"):
            name = prefix + "signatures_" + role
            try:
                data = json.loads(read(jit / (name + ".json")))["platforms"]["windows-x64"]
                version = str(data["module"]["version"] if prefix else data["version"])
            except (ValueError, KeyError, TypeError):
                version = None
            runtime["metadata"][name] = version
            if version != rows[0]["version_txt"]:
                warnings.append(f"{name} declares {version or 'unknown'}. Check LuaJIT2 runtime logs.")
    ready = all(runtime[k] for k in ("winmm", "injector", "standard_vm", "core_vm"))
    if runtime["version"] not in ("3.7.0", "3.7.1") or not ready:
        warnings.append("Check the installed DontStarveLuaJIT2 standard build and bootstrap.")
    peer = dict(version=mod_version(tween), dll=dll(tween, "dst_animation_tween"),
                plugin=sha(tween / "plugin_main.lua"))
    if peer["version"] and peer["version"] != "0.1.14":
        warnings.append("Retest R3 and animation tween together with this Workshop version.")
    return dict(platform="Win64", programs=rows, luajit2=runtime, workshop_tween=peer,
                warnings=warnings, eligible=bool(ready and all(r["profile"] and r["scripts_known"] and
                                                       r["version_matches"] for r in rows)),
                note="Eligibility checks the game files and common runtime only. Check each installation's bootstrap separately. "
                     "Runtime status, interpolation and visual parity need in-game checks.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--steamapps", type=Path, action="append")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    libraries = list(dict.fromkeys(p.resolve() for p in (args.steamapps or library_paths()) if p.is_dir()))
    if not libraries:
        parser.error("Steam library not found. Pass --steamapps PATH")
    report = preflight(libraries)
    result = json.dumps(report, indent=2, ensure_ascii=False)
    print(result)
    if args.out:
        path = args.out.resolve()
        if any(path == lib or lib in path.parents for lib in libraries):
            parser.error("Output cannot be in a Steam library")
        with path.open("x", encoding="utf-8") as stream:
            stream.write(result + "\n")
    return 0 if report["eligible"] else 2


if __name__ == "__main__":
    sys.exit(main())
