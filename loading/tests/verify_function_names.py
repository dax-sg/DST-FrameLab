"""Win64 optional differential for the reviewed stock save serializers.
The C++ fixture prepares the exact compile input via a pipe. No saves, user
mods, bytecode caches or game files are written. Only probe values are compared.
"""
import argparse, ctypes as ct, os, hashlib, subprocess, time, zipfile
from pathlib import Path
from verify_startup import reviewed_build

def verify(data, digest):
    if hashlib.sha256(data).hexdigest()!=digest:
        raise ValueError("unreviewed input")

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ("scripts","vm","adapter"):
        cli.add_argument("--"+name,type=Path,required=True)
    a=cli.parse_args()
    reviewed_build(a.scripts)
    vm=a.vm.resolve(strict=True)
    verify(vm.read_bytes(),"ffbae9249b1625f3407b8accc42a30b83f781cd94423eceed0c6af58a4cbfd80")
    with zipfile.ZipFile(a.scripts) as z:
        stock=z.read("scripts/dumper.lua")
    def prepare(data):
        return subprocess.run([a.adapter.resolve(strict=True),"--pipe"],input=data,capture_output=True,
                              creationflags=subprocess.CREATE_NO_WINDOW,timeout=5)
    if prepare(stock[:-1]+bytes([stock[-1]^1])).returncode!=5:
        raise ValueError("modified input must be rejected")
    result=prepare(stock)
    result.check_returncode()
    candidate=result.stdout
    if candidate==stock or candidate.count(b'\n')!=stock.count(b'\n'):
        raise ValueError("unexpected line layout")
    with os.add_dll_directory(str(vm.parent)):
        lib=ct.CDLL(str(vm))
    P,S,I,Z=ct.c_void_p,ct.c_char_p,ct.c_int,ct.c_size_t
    def bind(name,ret,*args):
        fn=getattr(lib,name); fn.restype=ret; fn.argtypes=args
        return fn
    new=bind('luaL_newstate',P)
    init=bind('luaL_openlibs',None,P)
    close=bind('lua_close',None,P)
    load=bind('luaL_loadbuffer',I,P,S,Z,S)
    call=bind('lua_pcall',I,P,I,I,I)
    top=bind('lua_settop',None,P,I)
    text=bind('lua_tolstring',S,P,I,P)
    L=new()
    if not L:raise MemoryError()
    def execute(source):
        data=source.encode() if isinstance(source,str) else source
        top(L,0)
        if load(L,data,len(data),b'@scripts/dumper.lua') or call(L,0,1,0):
            raise ValueError((text(L,-1,None) or b'error')[:200])
        return (text(L,-1,None) or b'').decode()
    try:
        init(L)
        execute("""
            if jit then jit.off() end
            local k=7
            function test_closed(x) return x+k end
            function test_plain(x) return x*3 end
            test_alias=math.floor
            function has_index(f)
                for i=1,80 do
                    local name,value=debug.getupvalue(f,i)
                    if not name then break end
                    if name=="c_functions" then return getmetatable(value)~=nil end
                end
                error("index not captured")
            end
            function save_pair(fn,v,fast)
                local ok,s=pcall(fn,v,"data",fast)
                if ok then return true,s end
                return false,type(s)
            end
        """)
        # The early server adapter must yield to host searchers and be
        # detached before the original dumper searcher is re-entered.
        header=(Path(__file__).resolve().parents[1]/"src/shard_names.hpp").read_text("utf-8")
        wrapper=header.split('R"FLBOOT(',1)[1].split(')FLBOOT"',1)[0]
        print(execute("local handoff=assert(loadstring([====[\n"+wrapper+"\n]====]))\n"+r"""
            local original_pkg,old_sim,old_loader=package,TheSim,kleiloadlua
            TheSim=newproxy()
            RequiredFilesForReload={}
            kleiloadlua=type
            local candidate=function()return "chosen" end
            local f=assert(loadstring(string.rep("\n",128)..
                "return function(key,...) "..string.rep("\n",23)..
                "if key=='dumper' then return response() end return 'forwarded',key,... end","@scripts/main.lua"))()
            package={loaders={false,f},loaded={},preload={}}
            local stock=assert(loadstring("return 1","@scripts/dumper.lua"))
            response=function()assert(package.loaders[2]==f);return stock end
            local function arm()
                assert(handoff(candidate)=="armed" and package.loaders[2]~=f)
                return package.loaders[2]
            end
            local wrapper=arm()
            local a,b,c=wrapper("brain",6)
            assert(a=="forwarded" and b=="brain" and c==6)
            assert(wrapper("dumper")==candidate and package.loaders[2]==f)
            assert(wrapper("dumper")==stock)
            WORLDGEN_MAIN=true;assert(handoff(candidate)=="guard");WORLDGEN_MAIN=nil
            DSTFastLoading={};assert(handoff(candidate)=="guard");DSTFastLoading=nil
            local other=assert(loadstring("return 2","@../mods/test/scripts/dumper.lua"))
            response=function()return other end
            assert(arm()("dumper")==other)
            response=function()return stock,"metadata" end
            local x,y=arm()("dumper");assert(x==stock and y=="metadata")
            response=function()return stock end
            wrapper=arm();package.loaders[2]=other
            assert(wrapper("dumper")==stock and package.loaders[2]==other)
            assert(handoff(candidate)=="searcher");package.loaders[2]=f
            wrapper=arm()
            local loaded=package.loaded
            package.loaded={}
            assert(wrapper("dumper")==stock and package.loaders[2]==f)
            package.loaded=loaded
            wrapper=arm();kleiloadlua=print
            assert(wrapper("dumper")==stock and package.loaders[2]==f)
            kleiloadlua=type
            assert(arm()("input")=="forwarded" and package.loaders[2]==f)
            package.preload.dumper=other;assert(handoff(candidate)=="foreign")
            package.preload.dumper=nil;package.loaded.dumper=true
            assert(handoff(candidate)=="foreign");package.loaded.dumper=nil
            response=function()error("real failure",0) end
            local ok,msg=pcall(arm(),"dumper")
            assert(not ok and msg=="real failure" and package.loaders[2]==f)
            package,TheSim,kleiloadlua=original_pkg,old_sim,old_loader
            RequiredFilesForReload,response=nil,nil
            return "PASS server handoff, owner changes, foreign path, generation, multireturn and exceptions"
        """))
        t=time.perf_counter()
        execute(stock)
        p3=(time.perf_counter()-t)*1000
        execute("assert(not has_index(DataDumper)); baseline=DataDumper; DataDumper=nil")
        t=time.perf_counter()
        execute(candidate)
        p4=(time.perf_counter()-t)*1000
        print("isolated VM initialization ms",round(p3,3),round(p4,3))
        print(execute("""
            assert(has_index(DataDumper))
            local old=math.floor
            test_alias=nil
            collectgarbage("collect")
            local repeated={a=23}
            local ring={}; ring.self=ring
            local n=0
            local function compare(v,fast)
                local a,b=save_pair(baseline,v,fast)
                local c,d=save_pair(DataDumper,v,fast)
                assert(a==c and b==d,"differential "..n)
                n=n+1
                return a
            end
            for _,value in ipairs({true,false,0,1.5,'a"b',{},{{1},foo=7},old,print,string.find,table.sort,
                type,debug.getinfo,test_plain,test_closed,{old,old},{x=test_closed},{a=repeated,b=repeated}}) do
                compare(value,false)
                compare(value,true)
                compare(value,false)
            end
            compare(nil,false)
            assert(compare(ring,false))
            assert(compare(old,false))
            local fake={out={}}
            function fake:InitSaveString() self.out={} end
            function fake:AppendSaveString(t) self.out[#self.out+1]=t or "" end
            function fake:RemoveLastCommaSaveString()
                if self.out[#self.out]=="," then self.out[#self.out]=nil end
            end
            function fake:GetSaveString() return table.concat(self.out) end
            TheSim=fake
            USE_SAVEBUFFER=true
            assert(compare({a=7,s="save",v={1,2,3}},true))
            USE_SAVEBUFFER=false
            return "PASS serializer pairs="..n
        """))
        execute("previous_dump=string.dump; string.dump=function() error('synthetic policy') end")
        execute(candidate)
        print(execute("assert(not has_index(DataDumper)); string.dump=previous_dump; return 'PASS wrapped API fallback'"))
    finally:
        close(L)

if __name__=="__main__": main()
