"""Offline, Windows x64 only. Compare two trusted source trees and one trusted
LuaJIT2 runtime. The harness never starts or connects to a game. Only find16_*
times complete Lua queries. The other spatial cases time the raw cell scan. Synthetic data is not a TPS measurement."""
import argparse
import ctypes as ct
import hashlib
import json
from pathlib import Path
from statistics import median
import subprocess
import time

P,I,U,S=ct.c_void_p,ct.c_int,ct.c_uint,ct.c_char_p
def bind(module,name,result,*args):
    fn=getattr(module,name)
    fn.restype=result
    fn.argtypes=args
    return fn

def build(zig,source,dest,is_new,peer=False):
    out=dest.with_suffix(".dll")
    subprocess.run([zig,"cc","-shared","-O3","-std=c11","-fno-strict-aliasing","-ffp-contract=off",
                    "-fno-ident","-s","-Wall","-Wextra","-Werror","-I",str(source/"src"),
                    *(["-DLAB144=1"] if is_new or peer else []),str(source/"tests/bench144.c" if peer else Path(__file__).with_name("bench144.c")),
                    "-o",str(out)],check=True)
    lib=ct.CDLL(str(out))
    bind(lib,"prepare",None,U,U)
    bind(lib,"run_lab",ct.c_uint64,U,U)
    bind(lib,"attach_lab",I,P,P,S)
    return lib

LUA=r"""
local function save(n)
    n.lastresult=n.status
    if n.children then for _,kid in pairs(n.children) do kid:SaveStatus() end end
end
local classes={}
for i=1,12 do
    local t={SaveStatus=save}
    t.__index=t
    classes[i]=t
end
local ids,packed={},{}
for j=1,512 do
    ids[100000+j]=j
    packed[j]=j
end
local tags={"character","_combat","monster","player","INLIMBO","_health","follower","wall"}
function test_tags(fn,count)
    local n=0
    for i=1,count do if fn(false,tags[1+((i-1)%8)]) then n=n+1 end end
    assert(n==count/4)
end
function test_gather(fn,count,mode)
    local list,key=(mode==1 and ids or packed),(mode==1 and 100001 or 1)
    for i=1,count do assert(fn(list,key)==131328) end
end
Ents={}
for i=1,768 do Ents[10000+i]={guid=10000+i} end
local req1,req2,dense={"_combat"},{"_combat","character"},{"_combat","_health"}
local deny,rare,broad={"sleepy"},{"merm","monster"},{"_combat","animal"}
function test_find(fn,count,moving)
    local checksum=0
    for i=1,count do
        local k=(i*37)%100
        local m,p=nil,nil
        if k<12 then
        elseif k<62 then m=req1
        elseif k<71 then m=req2
        elseif k<80 then m=dense
        elseif k<88 then p=rare
        elseif k<98 then p=broad
        else m=req1;p=rare end
        local result=fn(moving and i or 0,0,0,0,6+(i%16),m,deny,p)
        local n=#result
        checksum=checksum+n*100000+(n>0 and result[1].guid+result[n].guid or 0)
    end
    total=checksum
end
local bank={}
for j=1,256 do
    local t={}
    for i=1,49 do
        t[i]=setmetatable({status="ready",lastresult="ready",name="node",n=i},classes[(i%12)+1])
        if i>1 then
            local p=t[1+math.floor((i-2)/4)]
            local a=p.children or {}
            a[#a+1]=t[i];p.children=a
        end
    end
    bank[j]=t
end
function reset_bench()
    for _,t in ipairs(bank) do
        for _,e in ipairs(t) do e.status="ready";e.lastresult="ready" end
    end
end
function ai_bench(fn,count,mode)
    for i=1,count do
        local t=bank[((i-1)%256)+1]
        if mode>0 then
            for j=1,mode do
                local k=t[((i+j*17)%49)+1]
                k.status=k.status=="ready" and "run" or "ready"
            end
        end
        if not fn(900,t[1],save,"status","lastresult","children","SaveStatus","__index") then
            error("unexpected tree fallback")
        end
    end
end
function verify_tree()
    for _,t in ipairs(bank) do
        for _,e in ipairs(t) do assert(e.status==e.lastresult) end
    end
end
"""
cases=[
    ("grid_static",3200),("grid_moving",1700),("must_one",1300),("must_two",3200),
    ("any_moving",2000),("must_and_any",2400),("sync",160000),
    ("sort32",6000),("sort112",4800),("sort512",1600),("sort1800",420),
    ("pairs_dense",88),("pairs_sparse",640),("tree_stable",9000),
    ("tree_three",8000),("tree_full",3000),("tag_calls",240000),
    ("gather_hash",7000),("gather_array",15000),("must_dense",800),("any_dense",1100),("sync_children",136000),
    ("mixed_queries",2500),("find16_static",1200),("find16_moving",1200),
    ("pairs_existing",90),("pairs_append",40),("sort1800_zero",420),
    ("sort1800_equal",520),("sort1800_wide",420)]
def source_digest(base):
    root=base.resolve()/"src"
    digest=hashlib.sha256()
    for path in sorted(root.rglob("*"),key=lambda p:p.relative_to(root).as_posix()):
        if path.is_file() and path.suffix in (".h",".inc",".c"):
            digest.update(path.relative_to(root).as_posix().encode("utf8")+bytes([0]))
            digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()

def measure(options):
    out=options.output.resolve()
    out.mkdir(parents=True,exist_ok=False)
    if options.cpu>=0:
        kernel=ct.WinDLL("kernel32")
        current=bind(kernel,"GetCurrentThread",P)()
        if not bind(kernel,"SetThreadAffinityMask",ct.c_size_t,P,ct.c_size_t)(current,1<<options.cpu):
            raise OSError("Unable to set benchmark thread affinity")
    mods=[build(str(options.zig),options.base.resolve(),out/"ref",False,options.peer),
          build(str(options.zig),Path(__file__).resolve().parents[1],out/"new",True)]
    vm=ct.CDLL(str(options.vm.resolve()))
    L=bind(vm,"luaL_newstate",P)()
    if not L: raise RuntimeError("no state")
    load=bind(vm,"luaL_loadstring",I,P,S)
    call=bind(vm,"lua_pcall",I,P,I,I,I)
    get=bind(vm,"lua_getfield",None,P,I,S)
    number=bind(vm,"lua_tonumber",ct.c_double,P,I)
    pop=bind(vm,"lua_settop",None,P,I)
    def run(s):
        if load(L,s.encode("ascii")) or call(L,0,0,0):
            raise RuntimeError(bind(vm,"lua_tolstring",S,P,I,P)(L,-1,None))
    try:
        for i,m in enumerate(mods):
            if not m.attach_lab(vm._handle,L,("bench%d"%i).encode()):raise RuntimeError("VM mismatch")
        bind(vm,"luaL_openlibs",None,P)(L)
        run("jit.off();"+LUA)
        results={"peer":options.peer,"repeats":options.rounds,"cpu":options.cpu,"seed":options.seed,"warmups":2,
                 "runtime":hashlib.sha256(options.vm.read_bytes()).hexdigest(),
                 "base_source":source_digest(options.base),
                 "new_source":source_digest(Path(__file__).resolve().parents[1]),"cases":{}}
        for case,(name,reps) in enumerate(cases):
            if options.only and name not in options.only.split(","):continue
            values=[];checks=[]
            for pair in range(-2,options.rounds):
                times=[0,0];answer=[None,None]
                for side in ((0,1) if pair%2==0 else (1,0)):
                    m=mods[side]
                    if case<13 or 19<=case<=22 or case>=25:
                        m.prepare(case,(options.seed+pair*1951)&0xffffffff)
                        t=time.perf_counter_ns()
                        answer[side]=m.run_lab(case,reps)
                        times[side]=(time.perf_counter_ns()-t)/reps
                    else:
                        run("reset_bench();collectgarbage('collect');collectgarbage('stop')")
                        if case in (23,24):
                            m.prepare(case,(options.seed+pair*1951)&0xffffffff)
                            code="test_find(bench%d_find,%d,%s)"%(side,reps,"true" if case==24 else "false")
                        elif case==16:
                            m.prepare(case,101)
                            code="test_tags(bench%d_tag,%d)"%(side,reps)
                        elif case in (17,18):
                            code="test_gather(bench%d_gather,%d,%d)"%(side,reps,case-16)
                        else:code="ai_bench(bench%d,%d,%d)"%(side,reps,(0,3,49)[case-13])
                        if load(L,code.encode()):raise RuntimeError("syntax")
                        t=time.perf_counter_ns()
                        status=call(L,0,0,0)
                        times[side]=(time.perf_counter_ns()-t)/reps
                        if status:raise RuntimeError(name+": "+bind(vm,"lua_tolstring",S,P,I,P)(L,-1,None).decode())
                        if case in (23,24):
                            get(L,-10002,b"total")
                            answer[side]=int(number(L,-1))
                            pop(L,-2)
                            if answer[side]<=0:raise AssertionError("no results")
                        run("verify_tree();collectgarbage('restart')")
                if answer[0]!=answer[1]:raise AssertionError((name,pair,answer))
                if pair>=0:values.append(times);checks.append(answer[0])
            old=median(v[0] for v in values)
            new=median(v[1] for v in values)
            delta=median(100*(v[1]/v[0]-1) for v in values)
            wins=sum(y<x for x,y in values)
            print("%-17s %10.1f -> %10.1f ns  paired %+6.1f%%  %d/%d"%(name,old,new,delta,wins,len(values)),flush=True)
            results["cases"][name]=dict(reps=reps,old_ns=old,new_ns=new,paired_delta_pct=delta,wins=wins,pairs_ns=values,checksum=checks)
            (out/"timings.json").write_text(json.dumps(results,indent=2)+"\n",encoding="utf8")
    finally:bind(vm,"lua_close",None,P)(L)

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    for item in ("base","output","vm","zig"):ap.add_argument("--"+item,type=Path,required=True)
    ap.add_argument("--cpu",type=int,default=-1)
    ap.add_argument("--rounds",type=int,default=11)
    ap.add_argument("--seed",type=lambda s:int(s,0),default=0x9be7713)
    ap.add_argument("--peer",action="store_true",help="V8 to V8, use both revisions of the same fixture with LAB144 enabled")
    ap.add_argument("--only",default="")
    args=ap.parse_args()
    if args.rounds<1 or args.cpu<-1 or args.cpu>=64:ap.error("bad rounds/cpu")
    if args.only and set(args.only.split(","))-{name for name,_ in cases}:ap.error("unknown case")
    measure(args)
