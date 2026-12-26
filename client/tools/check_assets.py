"""Read-only verification of the 768513 animation allowlist against a local installation."""
import argparse
import io
import math
import re
import statistics
import struct
import zipfile
from pathlib import Path
import json
from collections import Counter

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return path.read_text(encoding="utf8")


def need(ok, description):
    if not ok:
        raise ValueError(str(description))


def check_assets(reference=None):
    src = read(ROOT/"src/animation_files.inc")
    manifest = re.findall(r'\{0x([0-9a-f]+)u, L"([^"]+)", ([A-Z_|]+)\}', src)
    need(len(manifest) == 23, "asset count")
    mask = {s: (int(bits, 16), set(kinds.split("|"))) for bits, s, kinds in manifest}
    need(mask["databundles/shaders.zip"] == (2047, {"FL_SHADERS"}), "shared shaders")
    lua = read(ROOT/"localmod/FrameLabClient/framelab_runtime.lua")
    allow = [re.findall(r'"(anim/[^\"]+)\.zip"', x) for x in lua.splitlines()
             if x.strip().startswith('{"anim/')]
    if reference is not None:
        assets = json.loads(read(reference))
    else:
        assets = {}
        for row in allow:
            names = [key.removeprefix("anim/") for key in row]
            build = names[0]
            banks = [n for n in names if "FL_ANIM_FILE" in mask["anim/"+n+".zip"][1]]
            need(banks, "missing animation source")
            assets[build] = {"sources": banks}
    need(len(allow) == len(assets) == 11, "asset list")
    combined = Counter()
    for i, (build, info) in enumerate(assets.items()):
        correct = [build] + [n for n in info["sources"] if n != build]
        need(allow[i] == ["anim/"+n for n in correct], "Lua asset order")
        if reference is not None:
            need(info["name"] == info["build"] == build, "name")
            need(1 <= info["textures"] <= 2 and not info["oversize"] and 0 < info["maxe"] <= 32, "limits")
            need(not info["matherr"] and not info["empty"] and info["drawn"] > 0, "animation elements")
            need(all(-.249 < lo <= hi < 1.249 for lo, hi in info["uv"][:2]), "UV range")
        for n in {build, *info["sources"]}:
            file = "anim/"+n+".zip"
            if n == build:
                need("FL_BUILD_FILE" in mask[file][1], "build member")
            if n in info["sources"]:
                need("FL_ANIM_FILE" in mask[file][1], "animation member")
            combined[file] |= 1 << i
    need(len(combined) == 22 and all(mask[k][0] == v for k, v in combined.items()), "asset mask")
    return assets


class Fields:
    def __init__(self, content):
        self.s = io.BytesIO(content)

    def get(self, fmt):
        block = struct.Struct("<"+fmt)
        return block.unpack(self.s.read(block.size))

    def number(self):
        return self.get("I")[0]

    def name(self):
        return self.s.read(self.number()).decode("utf8")

    def finish(self):
        # Some files have a trailing hash-to-name dictionary.
        if self.s.tell() < self.s.getbuffer().nbytes:
            for _ in range(self.number()):
                self.number()
                self.name()
        need(self.s.read() == b"", "unconsumed fields")


def inspect(folder, build, info):
    def asset(name, member):
        with zipfile.ZipFile(folder/(name+".zip")) as z:
            return Fields(z.read(member+".bin"))

    data = asset(build, "build")
    magic, _, symbols, total = data.get("4sIII")
    need(magic == b"BILD" and data.name() == build, "build identity")
    pages = [data.name() for _ in range(data.number())]
    need(1 <= len(pages) <= 2, "texture count")
    if "textures" in info:
        need(len(pages) == info["textures"], "reference texture count")
    parts = {}
    for _ in range(symbols):
        name, count = data.get("II")
        need(name not in parts, "duplicate symbol")
        parts[name] = [data.get("II16xII") for _ in range(count)]
    need(sum(map(len, parts.values())) == total, "symbol frame count")
    vertices = [data.get("6f") for _ in range(data.number())]
    data.finish()
    need(len(vertices) > 0, "vertex count")
    if "nvert" in info:
        need(len(vertices) == info["nvert"], "reference vertex count")
    need(all(math.isfinite(v) for row in vertices for v in row), "finite vertices")
    uv = [[min(column), max(column)] for column in list(zip(*vertices))[3:]]
    need(all(-.249 < lo <= hi < 1.249 for lo, hi in uv[:2]), "UV range")
    if "uv" in info:
        need(uv == info["uv"], "reference texture coordinates")
    for frames in parts.values():
        for _, _, offset, n in frames:
            need(n % 3 == 0 and (not n or offset+n <= len(vertices)), "mesh range")
    matched = absent = multiple = empty = maximum = clips = all_frames = 0
    common = []
    for bank in info["sources"]:
        stream = asset(bank, "anim")
        magic, _, ne, nf, nv, count = stream.get("4s5I")
        need(magic == b"ANIM", "animation signature")
        for _ in range(count):
            clip = stream.name()
            _, _, rate, frames = stream.get("BIfI")
            need(math.isfinite(rate) and rate > 0, "animation timing")
            clips += bool(frames)
            all_frames += frames
            nf -= frames
            for _ in range(frames):
                events = stream.get("16xI")[0]
                nv -= events
                stream.s.seek(4 * events, 1)
                found = 0
                elements = stream.number()
                maximum = max(elements, maximum)
                ne -= elements
                for _ in range(elements):
                    key, index, *matrix = stream.get("II4x7f")
                    need(all(math.isfinite(n) and abs(n) < 65000 for n in matrix[:6]), "transform")
                    verts = next((n for a, d, _, n in parts.get(key, ()) if a <= index < a+d), 0)
                    found += bool(verts)
                matched += found
                absent += elements-found
                multiple += found > 1
                empty += not found
                if clip.lower() in {"idle", "idle_loop", "closed", "idle_normal", "idle1", "walk_loop", "run_loop"}:
                    common.append(found)
        need((ne, nf, nv) == (0, 0, 0), "animation totals")
        stream.finish()
    summary = dict(missing=absent, drawn=matched, multiple=multiple, empty=empty, maxe=maximum,
                   frames=all_frames, animations=clips, idle=round(statistics.mean(common), 2) if common else 0)
    need(not empty and matched > 0 and 0 < maximum <= 32, "animation elements")
    if "frames" in info:
        for key, value in summary.items():
            need(info[key] == value, (build, key, value, info[key]))
    return all_frames


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="Path to DST, containing data and bin64")
    parser.add_argument("--manifest", type=Path, help="Also compare historical animation-assets.json metrics")
    args = parser.parse_args()
    checked = check_assets(args.manifest)
    folder = args.game.resolve(strict=True)/"data"
    records = re.findall(r'L"([^"]+)", ([A-Z_|]+)\}', read(ROOT/"src/animation_files.inc"))
    members = {"FL_BUILD_FILE": ["build.bin"], "FL_ANIM_FILE": ["anim.bin"],
               "FL_SHADERS": ["shaders/anim.ksh", "shaders/anim_skinned.ksh",
                              "shaders/anim_bloom.ksh", "shaders/anim_bloom_skinned.ksh"]}
    for name, kinds in records:
        with zipfile.ZipFile(folder/name) as z:
            for kind in kinds.split("|"):
                for member in members[kind]:
                    need(z.getinfo(member).file_size > 0, (name, member))
    count = sum(inspect(folder/"anim", build, item) for build, item in checked.items())
    print(len(records), "verified files,", len(checked), "builds,", count, "animation frame records")


if __name__ == "__main__":
    main()
