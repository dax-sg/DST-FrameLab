"""Read-only Windows x64 audit of FrameLab's own known plans and packages.
An offline unit fixture produces receipts from an inert PE image. No Windows
loader or game functions are called. Requires capstone >= 5 for decoding.
"""
from __future__ import annotations

import collections
import hashlib
from pathlib import Path
import re
import struct


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def digest(data):
    return hashlib.sha256(data).hexdigest()


class Image:
    def __init__(self, data, dll=False):
        self.data = data
        require(data[:2] == b"MZ" and len(data) >= 64, "DOS image")
        h = self.unpack("I", 60)[0]
        require(data[h:h+4] == b"PE\0\0", "PE signature")
        arch, n, _, _, _, sz, flags = self.unpack("HHIIIHH", h+4)
        require(arch == 0x8664 and 0 < n < 96 and bool(flags & 0x2000) == dll, "PE role/arch")
        p = h+24
        require(sz >= 240 and self.unpack("H", p)[0] == 0x20b, "PE32+ header")
        self.extent, headers = self.unpack("II", p+56)
        require(self.unpack("I", p+108)[0] >= 16 and p+sz+40*n <= headers <= len(data), "truncated PE")
        self.sections = {}
        for i in range(n):
            off = p+sz+40*i
            name = data[off:off+8].rstrip(b"\0").decode("ascii")
            size, va, raw, pos = self.unpack("IIII", off+8)
            flags = self.unpack("I", off+36)[0]
            end = va+max(raw, size)
            require(end <= self.extent and va >= headers and name not in self.sections, "invalid section")
            require(not raw or headers <= pos < pos+raw <= len(data), "section range")
            for lo, hi, ptr, length, _ in self.sections.values():
                require(end <= lo or va >= hi, "overlapping sections")
                require(not raw or not length or pos+raw <= ptr or pos >= ptr+length, "file overlap")
            self.sections[name] = (va, end, pos, raw, flags)
        require({".text", ".rdata", ".pdata", ".reloc"} <= self.sections.keys(), "missing runtime section")
        self.tables = [self.unpack("II", p+112+8*j) for j in range(16)]
        for k in ([0, 1, 3, 5] if dll else [1, 3, 5]):
            start, length = self.tables[k]
            require(length > 0 and (k != 3 or not length % 12), "runtime directory")
            self.span(start, length)
        require(self.sections[".text"][-1] & 0x20000000, "non executable text")

    def unpack(self, fmt, offset):
        size = struct.calcsize("<"+fmt)
        require(0 <= offset <= len(self.data)-size, "truncated structure")
        return struct.unpack_from("<"+fmt, self.data, offset)

    def span(self, rva, n, code=None):
        require(n > 0, "empty span")
        for name, (lo, hi, ptr, length, flags) in self.sections.items():
            if lo <= rva and rva+n <= min(hi, lo+length):
                if code is not None:
                    require(bool(flags & 0x20000000) == code, "unexpected section type")
                pos = ptr + rva-lo
                return self.data[pos:pos+n]
        raise ValueError("span outside file-backed section")

    def exports(self):
        start, _ = self.tables[0]
        entry = self.span(start, 40)
        count = struct.unpack_from("<I", entry, 24)[0]
        require(0 < count < 4096, "export count")
        names = struct.unpack_from("<I", entry, 32)[0]
        result = set()
        for (rva,) in struct.iter_unpack("<I", self.span(names, 4*count)):
            text = self.span(rva, 64).split(b"\0", 1)[0]
            result.add(text.decode("ascii"))
        return result


def parse_receipt(text):
    rows, active = {}, None
    for line in text.splitlines():
        if not line.startswith("PLAN17 "):
            continue
        fields = line.split()
        require(len(fields)>=2,"truncated plan")
        if fields[1] == "begin":
            _, _, build, role = fields
            require(active is None and role not in rows and role in ("client","server"), "ambiguous role")
            require(re.fullmatch(r"[0-9]+", build), "build")
            active = dict(build=build, sites=[])
            rows[role] = active
        elif fields[1] == "item":
            require(active is not None and len(fields) == 8, "plan row")
            active["sites"].append([fields[2], *map(int, fields[3:])])
        elif fields[1] == "end":
            require(active is not None and len(fields)==4 and fields[2] == "1", "incomplete plan")
            active["parts"] = int(fields[3])
            require(sum(s[-1] for s in active["sites"]) == active["parts"] > 65, "incomplete coverage")
            active = None
        else:
            raise ValueError("unexpected receipt")
    require(active is None and set(rows)=={"client","server"}, "missing role")
    require(re.search(r"\b[1-9]\d* kernel/preflight checks, 0 failed\b", text), "unit suite failed or missing")
    return rows


def decoder():
    import capstone as cs
    engine = cs.Cs(cs.CS_ARCH_X86,cs.CS_MODE_64)
    engine.detail = True
    return engine


def instructions(engine, data, copied=False):
    import capstone as cs
    from capstone.x86_const import X86_OP_MEM, X86_REG_RIP, X86_REG_EIP
    stream = list(engine.disasm(data,0))
    require(stream and sum(x.size for x in stream)==len(data), "partial instruction")
    if copied:
        for ins in stream:
            # These Win64 accessors end with an indirect vtable tail call.
            # The two audited forms have no IP-dependent operand. Never
            # treat a general jump/call as relocatable.
            if (ins is stream[-1] and len(stream)==2 and
                    data.hex() in {"488b01ff6030", "488b01ff6038"}):
                continue
            require(not any(ins.group(k) for k in (cs.CS_GRP_CALL, cs.CS_GRP_JUMP,
                        cs.CS_GRP_RET, cs.CS_GRP_INT, cs.CS_GRP_IRET, cs.CS_GRP_BRANCH_RELATIVE)),
                    "control flow in copied window")
            require(not any(o.type==X86_OP_MEM and o.mem.base in (X86_REG_RIP,X86_REG_EIP)
                            for o in ins.operands), "PC-relative copied operand")
    return stream


def validate_image(image, plan):
    engine = decoder()
    count = collections.Counter()
    previous=0
    for name, start, width, off, span, parts in sorted(plan["sites"],key=lambda x:x[1]):
        require(previous <= start and 0 <= off and 0 < width <= 64 and off+width <= span <= 128,
                "overlap or width")
        require(parts == 1+int((start>>12)!=((start+width-1)>>12)), "page split")
        previous=start+width
        if name in {"sj_srv_patch_vtable_slot","sj_srv_install_opt1_bullet","r3_bind_one"}:
            require(not off and width == span == 8 and start % 8 == 0, "pointer slot")
            image.span(start,8,False)
            count["pointers"]+=1
            continue
        verified=image.span(start-off,span,True)
        if name=="sj_srv_install_detour_masked":
            require(5 <= width <= 16 and off==0, "entry span")
            instructions(engine, verified[:width],True)
            count["copied"]+=1
        elif name in {"sj_srv_patch_bytes_masked","sj_srv_install_opt31_rm3_preser"}:
            if off:
                require(width==1, "unsupported field")
                inst=next(engine.disasm(verified,0),None)
                require(inst is not None, "missing field instruction")
                # PhysicsComponent::Deserialize only changes the low byte of
                # the field offset. Capstone 5 reports the operand width as
                # the displacement width here. Verify the entire cmp/je/mov
                # sequence and the two offsets, including the upper bytes.
                if off==3 and span==16:
                    require(verified.hex() in {
                        "663983ec000000740b668983f0000000",
                        "663983ac000000740b668983b0000000"
                    } and inst.disp_offset==3 and inst.size==7 and
                            len(instructions(engine,verified))==3,"unrecognised field pair")
                else:
                    require((off,width) in ((inst.imm_offset,inst.imm_size),(inst.disp_offset,inst.disp_size)),
                            "not a full instruction field")
                count["fields"]+=1
            else:
                code=instructions(engine,verified[:width])
                if width==5:
                    require(len(code)==1 and code[0].mnemonic=="call","unexpected direct call")
                count["replaced"]+=1
        else:
            raise ValueError("unclassified plan site "+name)
    require(sum(count.values())==len(plan["sites"]) and count["copied"]>0,"no verified windows")
    return dict(**count, logical=len(plan["sites"]), parts=plan["parts"])


def package(path,role,version):
    file=Path(path)
    data=file.read_bytes()
    im=Image(data,True)
    exports=im.exports()
    require({"dst_plugin_init","dst_plugin_get_info"} <= exports,"entry exports missing")
    require(("integrated "+role+" v="+version+" ").encode() in data,"wrong role or revision")
    require(b"P17_STUDY" not in data and b"PLAN17 begin" not in data, "instrumented build")
    return dict(sha256=digest(data),size=len(data),exports=sorted(exports),
                unwind_entries=im.tables[3][1]//12)
