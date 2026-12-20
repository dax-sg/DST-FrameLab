"""Check FrameLab's R3 table against local DST and ANGLE files, without loading DLLs."""
from pathlib import Path
import argparse
import re
import struct


class Win64Image:
    def __init__(self, path):
        data = path.read_bytes()
        pe = struct.unpack_from("<I", data, 60)[0]
        if data[pe:pe+6] != b"PE\0\0\x64\x86" or data[pe+24:pe+26] != b"\x0b\x02":
            raise ValueError(f"expected Win64: {path.name}")
        count, opt = struct.unpack_from("<H12xH", data, pe+6)
        size = struct.unpack_from("<I", data, pe+24+56)[0]
        if not 0 < size <= 256 * 1024**2 or count > 96 or opt < 128:
            raise ValueError(f"unexpected image dimensions: {path.name}")
        self.image = bytearray(size)
        self.exports, self.imports = struct.unpack_from("<I4xI", data, pe+24+112)
        for i in range(count):
            rva, length, pos = struct.unpack_from("<III", data, pe+24+opt+40*i+12)
            if rva+length > size or pos+length > len(data):
                raise ValueError(f"truncated section: {path.name}")
            self.image[rva:rva+length] = data[pos:pos+length]

    def word(self, rva):
        return struct.unpack_from("<I", self.image, rva)[0]

    def name(self, rva):
        return self.image[rva:self.image.index(0, rva)].decode("ascii")

    def symbols(self):
        base, _, count, _, names, ordinals = struct.unpack_from("<6I", self.image, self.exports+16)
        return {base + struct.unpack_from("<H", self.image, ordinals+2*i)[0]:
                self.name(self.word(names+4*i)) for i in range(count)}

    def angle_imports(self):
        entry = self.imports
        while self.word(entry+12):
            dll = self.name(self.word(entry+12)).lower()
            slot = self.word(entry+16)
            src = self.word(entry) or slot
            entry += 20
            if dll not in ("libegl.dll", "libglesv2.dll"):
                continue
            while True:
                value = struct.unpack_from("<Q", self.image, src)[0]
                if not value:
                    break
                yield slot, dll, (value & 65535 if value >> 63 else self.name(value+2))
                src += 8
                slot += 8


def verify(game, deps):
    src = Path(__file__).resolve().parents[1] / "src"
    text = "\n".join((src / filename).read_text(encoding="utf8") for filename in ("r3_bind.inc", "r3_hooks.inc"))
    pattern = r'(?:r3_verify_entry|R3_ENTRY|R3_ENDPOINT|\bF)\(\s*(0x[0-9a-fA-F]+),\s*"?(\w+)'
    build=(game/"version.txt").read_text(encoding="utf-8-sig").strip()
    if build not in {"765779","768513","768736"}:
        raise ValueError("Unreviewed client")
    text=re.sub(r"(?ms)^#if FL_GAME_BUILD == 765779\n(.*?)^#else\n(.*?)^#endif\n",
                lambda found: found[1] if build=="765779" else found[2],text)
    pairs = re.findall(pattern, text)
    expected = {int(address, 16): (name if name.startswith("egl") else "gl"+name) for address, name in pairs}
    if len(expected) != len(pairs) or len(set(expected.values())) != 48:
        raise ValueError("R3 endpoint coverage changed")
    bin64 = game / "bin64"
    imports = list(Win64Image(bin64 / "dontstarve_steam_x64.exe").angle_imports())
    # Ordinals belong to a specific DLL. LuaJIT2's plugin_render_angle first
    # resolves each original ordinal in the stock module, then looks up that
    # name in its own ANGLE module (GameOpenGl.cpp, BuildOrdinalNameMap).
    stock = {"libegl.dll": Win64Image(bin64 / "libEGL.dll").symbols(),
             "libglesv2.dll": Win64Image(bin64 / "libGLESv2.dll").symbols()}
    host = {"libegl.dll": set(Win64Image(deps / "ds_libEGL.dll").symbols().values()),
            "libglesv2.dll": set(Win64Image(deps / "ds_GLESv2.dll").symbols().values())}
    actual = {slot: (dll, stock[dll].get(key) if isinstance(key, int) else key)
              for slot, dll, key in imports}
    for slot, name in expected.items():
        dll = "libegl.dll" if name.startswith("egl") else "libglesv2.dll"
        if actual.get(slot) != (dll, name):
            raise ValueError(f"game R3 import mismatch: {name}")
        if name not in host[dll]:
            raise ValueError(f"host ANGLE missing export: {name}")
    print(f"R3 stock ANGLE imports and host named exports: {len(expected)} verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--deps", type=Path, required=True)
    args = parser.parse_args()
    verify(args.game, args.deps)
