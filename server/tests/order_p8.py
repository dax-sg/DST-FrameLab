"""Run from an ASCII source mirror. Never attaches to any game."""
import argparse
from bench144 import Path, ct, subprocess, bind, P, I, S, U

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ("zig","vm","out"):
        p.add_argument("--"+k,type=Path,required=True)
    opt=p.parse_args()
    here=Path(__file__).resolve().parent
    dst=opt.out.resolve()
    dst.mkdir(parents=True,exist_ok=False)
    dll=dst/"order.dll"
    subprocess.run([opt.zig,"cc","-shared","-O3","-std=c11","-fno-strict-aliasing","-ffp-contract=off",
        "-fno-ident","-s","-Wall","-Wextra","-Werror","-I",str(here.parent/"src"),"-DLAB144=1",
        str(here/"order_p8.c"),"-o",str(dll)],check=True)
    u=ct.CDLL(str(dll))
    vm=ct.CDLL(str(opt.vm.resolve()))
    L=bind(vm,"luaL_newstate",P)()
    if not L: raise RuntimeError("VM")
    def run(s):
        if (bind(vm,"luaL_loadstring",I,P,S)(L,s.encode("ascii")) or
            bind(vm,"lua_pcall",I,P,I,I,I)(L,0,0,0)):
            raise RuntimeError(bind(vm,"lua_tolstring",S,P,I,P)(L,-1,None))
    try:
        if not bind(u,"order_setup",I,P,P)(vm._handle,L):raise RuntimeError("layout")
        bind(vm,"luaL_openlibs",None,P)(L)
        mutate=bind(u,"perturb",U,U)
        run("""jit.off()
        Ents={}
        for i=10001,10768 do Ents[i]={id=i} end
        local old
        function loop(n,hide,added)
           local a,b={"fl8load"},{"fl8omit"}
           for j=1,n do
             local r=host_find(0,0,0,0,8,a,b)
             assert(r~=old)
             local index=0
             for i=hide and 766 or 767,0,-1 do
               if i%4~=0 or i==0 and added then
                  index=index+1
                  assert(r[index]==Ents[10001+i],j.." @"..index)
               end
             end
             assert(#r==index)
             r[1]=false
             old=r
           end
        end
        loop(64)
        """)
        def check(n,label):
            got=mutate(0)
            if got!=n:raise RuntimeError(f"{label} expected {n} callbacks, got {got}")
        check(2,"62 reuses")
        run("loop(2) Ents[10768]={changed=true} loop(1)")
        check(4,"burst cap, live Ents")
        mutate(1)
        run("loop(4)")
        check(6,"clock")
        mutate(2)
        run("loop(3,true)")
        check(8,"hidden")
        mutate(3)
        run("loop(3,true,true)")
        check(10,"previously excluded")
        mutate(4)
        run("loop(3,true,true)")
        check(12,"transfer")
        mutate(5)
        run("loop(3,true,true)")
        check(15,"hooks disabled")
        print("PASS LuaJIT2 full find, 83 fresh tables in reversed host order, 15 engine calls")
        mutate(6)
        run("loop(2,true,true)")
        check(17,"fresh owner")
        mutate(7)
        run("""local a,b={"fl8load"},{"fl8omit"}
        for j=1,60 do
            if j%7==1 then
                Ents={}
                if j%2==0 then for i=1,12000 do Ents[i]=false end end
                for i=10001,10768 do Ents[i]={i,j} end
            end
            if j%5==0 then for k=20000,22000+j do Ents[k*5]=k end end
            local remove=10001+(j*11)%766
            if remove%4==1 then remove=remove+1 end
            Ents[remove]=nil
            local r=host_find(0,0,0,0,8,a,b)
            local placed=0
            for i=766,0,-1 do
                if i%4~=0 or i==0 then
                    placed=placed+1
                    assert(rawequal(rawget(r,placed),rawget(Ents,10001+i)))
                end
            end
            assert(placed==576)
            Ents[remove]={remove}
        end""")
        check(17,"60 live slot checks")
        run("setmetatable(Ents,{}) loop(1,true,true) setmetatable(Ents,nil)")
        check(18,"metatable fallback")
        print("PASS 34560 live slots, stale hints, new tables, numeric holes, resizing, metatable")
    finally:
        bind(vm,"lua_close",None,P)(L)

if __name__=="__main__":
    main()
