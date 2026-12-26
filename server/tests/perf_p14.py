"""CPU-only P13/P14 latency comparison using the real Lua adapter and an
isolated test visitor. Each frame has two native calls and 62 validated
fresh outputs. Includes the VM call overhead, excludes game scheduling.
"""
import argparse
import ctypes as ct
import hashlib
import json
from pathlib import Path
from statistics import median
from time import perf_counter_ns as now
from perf_p13 import Fixture

def frame(obj):
    baseline = obj.tick(1)
    t = now()
    first = obj.value(b"single")
    a = now()
    second = obj.value(b"single")
    b = now()
    tail = obj.value(b"rest")
    c = now()
    if first != 576 or second != 576 or tail != 576*62 or obj.tick(0)-baseline != 2:
        raise RuntimeError("Unexpected order, count or bypass")
    return a-t, b-a, b-t, c-b, c-t

def main():
    opts = argparse.ArgumentParser(description=__doc__)
    for name in ("ref", "vm", "out", "zig"):
        opts.add_argument("--"+name, type=Path, required=True)
    args = opts.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    vm = ct.CDLL(str(args.vm.resolve()))
    peers = []
    records = {}
    labels = ("one", "two", "both", "rest", "batch")
    try:
        for name, src in (("ref", args.ref), ("new", Path(__file__).resolve().parents[1])):
            obj = Fixture(vm, src, out/(name+".dll"), args.zig)
            peers.append(obj)
            obj.run("""
                local a,b={"fl8load"},{"fl8omit"}
                local function once()
                    local r=host_find(0,0,0,0,8,a,b)
                    assert(r[1]==Ents[10768] and r[576]==Ents[10002])
                    return #r
                end
                single=once
                function rest()
                    local n=0
                    for i=3,64 do n=n+once() end
                    return n
                end
            """)
        for mode, layout in enumerate(["array","hash"]):
            for obj in peers:
                obj.run("fresh(%d)" % mode)
                for _ in range(8):
                    frame(obj)
            pairs = []
            for trial in range(24):
                result = [None,None]
                for idx in (trial%2,1-trial%2):
                    # 16 frames include two complete hint refresh intervals.
                    result[idx] = [frame(peers[idx]) for _ in range(16)]
                pairs.append(result)
            for col, name in enumerate(labels):
                ns = [[median(row[col] for row in side) for side in pair] for pair in pairs]
                old, new = map(median, zip(*ns))
                delta = median((b/a-1)*100 for a,b in ns)
                wins = sum(b<a for a,b in ns)
                records[layout+"_"+name] = dict(ns=ns, p13=old, p14=new, delta_pct=delta, wins=wins)
                print(layout, name, round(old), round(new), round(delta, 1), wins)
        data = dict(repeat_objects=[o.obj_hash for o in peers],validator_objects=[o.validator for o in peers], vm=hashlib.sha256(args.vm.read_bytes()).hexdigest(),
                    frames_per_block=16, blocks=24, measurements=records)
        (out/"summary.json").write_text(json.dumps(data,indent=2)+"\n",encoding="utf8")
    finally:
        for obj in peers:
            obj.close()

if __name__ == "__main__":
    main()
