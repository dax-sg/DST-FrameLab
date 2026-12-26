"""Compare a linked V8 fixture, using two trusted local source trees with the
same bench144 test. No game or distribution code is loaded. Windows x64.
The kernel still uses a synthetic test entry, not a production measurement.
"""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
from types import SimpleNamespace

def hashfile(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ("ref","candidate","vm","zig","out"):
        p.add_argument("--"+k,type=Path,required=True)
    p.add_argument("--cpu",type=int,default=-1)
    p.add_argument("--rounds",type=int,default=11)
    p.add_argument("--only",default="grid_static,pairs_dense,pairs_existing,sort1800")
    a=p.parse_args()
    tree=a.candidate.resolve()
    reference=a.ref.resolve()
    for name in ["bench144.c","bench144.py"]:
        if hashfile(tree/"server/tests"/name)!=hashfile(reference/"server/tests"/name):
            raise ValueError("fixtures differ")
    sys.path.insert(0,str(tree/"server/tests"))
    import bench144 as bench
    if not set(a.only.split(",")).issubset({k for k,n in bench.cases}):
        raise ValueError("unknown test")
    cc=shutil.which("gcc.exe")
    if not cc: raise RuntimeError("GCC required")
    objects={}
    def build(zig,source,dest,is_new,peer=False):
        out=dest.with_suffix(".dll")
        base=source.parent
        inp=source/"tests/bench144.c"
        build_dir=dest.parent/(dest.stem+"-objects")
        build_dir.mkdir()
        def run(argv):
            subprocess.run(argv,cwd=build_dir,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
        run([zig,"cc","-c","-O3","-std=c11","-target","x86_64-windows-gnu","-fno-strict-aliasing",
             "-ffp-contract=off","-fno-ident","-Wall","-Wextra","-Werror","-I",source/"src",
             "-DFL_V8_LINK=1","-DLAB144=1",inp,"-o","fixture.o"])
        files=["core/math/matrix.c","core/physics/adjacency.c","core/physics/slab.c",
               "core/spatial/cache.c","core/spatial/order.c","core/spatial/repeat.c",
               "core/runtime/cpu.c","core/runtime/modules.c","core/runtime/pipeline.c","server/src/groups.c"]
        if (base/"core/spatial/validate.c").exists():
            files.append("core/spatial/validate.c")
        run([cc,"-O3","-std=gnu11","-DNDEBUG","-ffp-contract=off","-DNOMINMAX","-DWIN32_LEAN_AND_MEAN",
             "-D_CRT_SECURE_NO_WARNINGS","-D_WIN32_WINNT=0x0A00","-c",*[base/k for k in files]])
        obj=[Path(k).stem+".o" for k in files]
        # The fixture never uses the loading module. Fail loudly if this changes.
        (build_dir/"unavailable.c").write_text("#include <stdlib.h>\ndouble fl_loader_metric(int k){(void)k;abort();}\n",encoding="ascii")
        run([cc,"-c","unavailable.c"])
        obj.append("unavailable.o")
        run([cc,"-shared","-s","-o",out,"fixture.o",*obj,"-static","-static-libgcc","-lpsapi"])
        objects[dest.stem]={k:hashfile(build_dir/k) for k in ["fixture.o"]+obj}
        lib=ctypes.CDLL(str(out))
        bench.bind(lib,"prepare",None,bench.U,bench.U)
        bench.bind(lib,"run_lab",ctypes.c_uint64,bench.U,bench.U)
        bench.bind(lib,"attach_lab",bench.I,bench.P,bench.P,bench.S)
        return lib
    bench.build=build
    bench.measure(SimpleNamespace(output=a.out,base=reference/"server",vm=a.vm,zig=a.zig.resolve(),
                   cpu=a.cpu,rounds=a.rounds,seed=0x9be7713,only=a.only,peer=True))
    (a.out/"objects.json").write_text(json.dumps(objects,indent=2),encoding="utf8")

if __name__=="__main__":
    main()
