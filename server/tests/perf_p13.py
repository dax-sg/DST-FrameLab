"""Paired CPU-only measurements. Both arguments are trusted ASCII mirrors.
The host tie-order callback is synthetic. Times never represent game TPS."""
from bench144 import Path,ct,subprocess,hashlib,bind,P,I,U,S
from statistics import median
import time, argparse,json,shutil
here=Path(__file__).resolve().parent

class Fixture:
    def __init__(self,vm,source,dll,zig):
        # Match the V8 build boundary. Zig compiles only the Lua adapter,
        # GCC separately compiles repeat.c and the other runtime objects.
        cc=shutil.which("gcc.exe")
        if not cc:raise RuntimeError("GCC required")
        base,out,dest=source.parent,dll,dll
        inp=here/"perf_p9.c"
        build_dir=dest.parent/(dest.stem+"-objects")
        build_dir.mkdir()
        def run(argv):
            subprocess.run(argv,cwd=build_dir,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
        run([zig,"cc","-c","-O3","-std=c11","-target","x86_64-windows-gnu","-fno-strict-aliasing",
             "-ffp-contract=off","-fno-ident","-Wall","-Wextra","-Werror","-I",source/"src","-I",source/"tests",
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
        self.obj_hash=hashlib.sha256((build_dir/"repeat.o").read_bytes()).hexdigest()
        self.validator=hashlib.sha256((build_dir/"validate.o").read_bytes()).hexdigest() if "validate.o" in obj else None
        self.vm=vm
        self.unit=ct.CDLL(str(dll))
        self.L=bind(vm,"luaL_newstate",P)()
        if not self.L or not bind(self.unit,"init_bench",I,P,P)(vm._handle,self.L):raise RuntimeError("runtime")
        self.tick=bind(self.unit,"perturb",U,U)
        self.pcall=bind(vm,"lua_pcall",I,P,I,I,I)
        self.fetch=bind(vm,"lua_getfield",None,P,I,S)
        self.read=bind(vm,"lua_tonumber",ct.c_double,P,I)
        self.pop=bind(vm,"lua_settop",None,P,I)
        bind(vm,"luaL_openlibs",None,P)(self.L)
        self.run("""jit.off()
        local a,b={"fl8load"},{"fl8omit"}
        function batch()
            local sum=0
            for j=1,64 do
                local r=host_find(0,0,0,0,8,a,b)
                assert(r[1]==Ents[10768] and r[576]==Ents[10002])
                sum=sum+#r
            end
            return sum
        end
        function grid() return parts(0) end
        function allocate() return parts(1) end
        function gather() return parts(2) end
        function fresh(n)
            Ents={}
            if n==0 then for j=1,12000 do Ents[j]=j end
            else for j=1,56000 do Ents[50001+3*j]=j end end
            for j=1,768 do Ents[j+10000]={id=j} end
            collectgarbage("collect")
        end""")
    def error(self):
        raise RuntimeError(bind(self.vm,"lua_tolstring",S,P,I,P)(self.L,-1,None))
    def run(self,s):
        if bind(self.vm,"luaL_loadstring",I,P,S)(self.L,s.encode("ascii")) or self.pcall(self.L,0,0,0):self.error()
    def value(self,k):
        self.fetch(self.L,-10002,k)
        if self.pcall(self.L,0,1,0):self.error()
        n=self.read(self.L,-1)
        self.pop(self.L,0)
        return n
    def frame(self):
        a=self.tick(1)
        start=time.perf_counter_ns()
        n=self.value(b"batch")
        dt=time.perf_counter_ns()-start
        if n!=64*576 or self.tick(0)-a!=2:raise RuntimeError("wrong result or engine count")
        return dt/64
    def close(self):
        bind(self.vm,"lua_close",None,P)(self.L)

def main():
    opts=argparse.ArgumentParser(description=__doc__)
    for name in ["ref","vm","out","zig"]:opts.add_argument("--"+name,required=True,type=Path)
    o=opts.parse_args()
    out=o.out.resolve()
    out.mkdir(parents=True,exist_ok=False)
    vm=ct.CDLL(str(o.vm.resolve()))
    kernels=[Fixture(vm,src,out/(key+".dll"),o.zig) for key,src in [("ref",o.ref),("new",here.parent)]]
    results={}
    try:
        for idx,case in enumerate(["array","hash"]):
            for obj in kernels:
                obj.run("fresh(%d)"%idx)
                for _ in range(8):obj.frame()
            for mode in ("batch","grid","allocate","gather"):
                pairs=[]
                for trial in range(-2,19):
                    pair=[0.,0.]
                    for j in (trial%2,1-trial%2):
                        obj=kernels[j]
                        cost=(median(obj.frame() for _ in range(6)) if mode=="batch" else obj.value(mode.encode()))
                        if cost<=0:raise RuntimeError(mode)
                        pair[j]=round(cost,5)
                    if trial>=0:pairs.append(pair)
                a,b=map(median,zip(*pairs))
                delta=median((y/x-1)*100 for x,y in pairs)
                results[case+"_"+mode]=dict(ns=pairs,p12=a,p13=b,delta_pct=delta,wins=sum(y<x for x,y in pairs))
                print(case,mode,round(a),round(b),round(delta,1),results[case+"_"+mode]["wins"])
    finally:
        for obj in kernels:obj.close()
    data=dict(repeat_objects=[obj.obj_hash for obj in kernels],loops=256,frames_per_block=6,measurements=results,vm=hashlib.sha256(o.vm.read_bytes()).hexdigest())
    (out/"summary.json").write_text(json.dumps(data,indent=2),encoding="utf8")
if __name__=="__main__": main()
