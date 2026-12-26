"""Offline Win64 soak of the real LuaJIT2 adapter and a synthetic DST visitor.
Each logical frame uses the same two native calls plus 62 validated results.
The process is isolated. There is no game, wall-clock FPS estimate or VM patch.
"""
from pathlib import Path
from statistics import median
from time import perf_counter
import argparse
import ctypes as ct
import hashlib
import json
import psutil
from perf_p13 import Fixture

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for field in ("vm","out","zig"):
        ap.add_argument("--"+field,required=True,type=Path)
    ap.add_argument("--blocks",type=int,default=256)
    ap.add_argument("--frames",type=int,default=1024)
    args=ap.parse_args()
    if not 16<=args.blocks<=8192 or not 16<=args.frames<=8192:
        ap.error("blocks and frames must each be between 16 and 8192")
    out=args.out.resolve()
    out.mkdir(parents=True,exist_ok=False)
    proc=psutil.Process()
    proc.nice(psutil.BELOW_NORMAL_PRIORITY_CLASS)
    vm=ct.CDLL(str(args.vm.resolve()))
    host=Fixture(vm,Path(__file__).resolve().parents[1],out/"soak.dll",args.zig)
    samples=[]
    start=perf_counter()
    try:
        host.run("""
        function exact()
            local a,b={"fl8load"},{"fl8omit"}
            local prev=nil
            for pass=1,64 do
                local r=host_find(0,0,0,0,8,a,b)
                assert(#r==576 and r~=prev)
                local j=0
                for i=768,1,-1 do
                    if (i-1)%4~=0 then
                        j=j+1
                        assert(r[j]==Ents[i+10000])
                    end
                end
                assert(j==576)
                r[1]=nil
                prev=r
            end
            return 576*64
        end
        function heap() return collectgarbage("count") end
        """)
        for block in range(args.blocks):
            host.tick(4)  # old world indices must expire
            host.run("fresh(%d)"%(block%2))
            if block%3==0:
                host.tick(7)  # invalidate every optional hash hint
            start_hits=host.tick(0)
            for f in range(args.frames):
                if not f:
                    host.tick(1)
                    if host.value(b"exact")!=576*64:raise RuntimeError("result")
                else:
                    host.frame()
            if host.tick(0)-start_hits!=args.frames*2:raise RuntimeError("unexpected native count")
            before=host.value(b"heap")
            # Only the fixture uses this collection, outside measured queries.
            host.run('collectgarbage("collect")')
            samples.append(dict(block=block,layout=block%2,seconds=round(perf_counter()-start,4),
                                heap_KiB=before,live_KiB=host.value(b"heap"),
                                private=proc.memory_info().private,handles=proc.num_handles()))
    finally:
        host.close()
    changes=[]
    for layout in (0,1):
        group=samples[layout::2]
        n=min(16,len(group)//3)
        changes.append({k:median(s[k]for s in group[-n:])-median(s[k]for s in group[:n])
                        for k in ("private","live_KiB","handles")})
    frames=args.blocks*args.frames
    meta=dict(frames=frames,queries=frames*64,items=frames*64*576,transfers=args.blocks,
              checked_full_outputs=args.blocks*64,seconds=round(perf_counter()-start,3),
              vm=hashlib.sha256(args.vm.read_bytes()).hexdigest(),repeat=host.obj_hash,validator=host.validator,
              delta=changes,peak_private=max(x["private"]for x in samples))
    (out/"soak.json").write_text(json.dumps(dict(meta=meta,samples=samples),indent=2)+"\n",encoding="utf8")
    print(json.dumps(meta))
if __name__=="__main__":
    main()
