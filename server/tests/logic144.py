"""Check the stock Lua tree and the plugin adapter inside a standalone VM.
The host, clock, events, entities and engine order callback use test fixtures. No game process."""
import argparse
import ctypes as ct
import hashlib
from pathlib import Path
import subprocess
import zipfile
from lua_package import plugin_chunk
from bench144 import bind,P,I,S

HERE=Path(__file__).resolve().parent
MOD=HERE.parent/"localmod"/"FrameLab"
def verify(args):
    out=args.output.resolve()
    out.mkdir(parents=True,exist_ok=True)
    test=out/"logic144.dll"
    subprocess.run([str(args.zig),"cc","-shared","-O3","-std=c11","-DFL_LOCAL_MOD=1",
                    "-ffp-contract=off","-fno-strict-aliasing","-Werror","-Wall","-Wextra","-s",
                    str(HERE/"logic144.c"),str(HERE.parent/"src"/"arena.c"),"-o",str(test)],check=True)
    dll=ct.CDLL(str(test))
    vm=ct.CDLL(str(args.vm.resolve()))
    bind(dll,"lab_query",I,P,P)
    new=bind(vm,"luaL_newstate",P)
    libs=bind(vm,"luaL_openlibs",None,P)
    load=bind(vm,"luaL_loadbuffer",I,P,S,ct.c_size_t,S)
    call=bind(vm,"lua_pcall",I,P,I,I,I)
    err=bind(vm,"lua_tolstring",S,P,I,P)
    close=bind(vm,"lua_close",None,P)
    with zipfile.ZipFile(args.scripts) as z:
        sources={name:z.read("scripts/"+name+".lua") for name in ("class","behaviourtree")}
    for name,data in sources.items():print("Input",name,hashlib.sha256(data).hexdigest(),flush=True)
    for jit,workshop in ((False,False),(True,True)):
        L=new()
        if not L:raise RuntimeError("state creation")
        try:
            if not dll.lab_query(vm._handle,L):raise RuntimeError("unsupported VM")
            libs(L)
            def run(data,name="test"):
                if type(data) is str:data=data.encode("utf8")
                if load(L,data,len(data),name.encode("ascii")) or call(L,0,0,0):
                    raise RuntimeError(name+": "+err(L,-1,None).decode("utf8",errors="replace"))
            run("jit.on()" if jit else "jit.off()")
            run(sources["class"],"scripts/class.lua")
            run('package.loaded["class"]=true')
            run(sources["behaviourtree"],"scripts/behaviourtree.lua")
            run("""GLOBAL=_G; CWD="C:/test/data"; TheWorld={ismastersim=true}
TheSim={GetTick=function()return 22 end}
function AddSimPostInit(fn)fn()end
package.loadlib=function(path,sym)
    assert(path==expected_path,"path: "..path)
    if sym=="luaopen_framelab_prewarm" then return function(n) assert(n==2) return true end end
    if sym=="luaopen_framelab_loading" then
        return function(join,jump,preload,threads,memory,profile)
            assert(join==1 and jump==0 and preload==0 and threads==0 and memory==0 and profile==0)
            return "offline loading mock"
        end
    end
    assert(sym=="luaopen_framelab_dst_768513")
    return function(client)assert(client==false);return lab_q end
end
stock_update=BT.Update
function getContext(client)
    return {has_luajit=true,is_windows=true,is_client=client,mod_env={modname="FrameLab"}}
end""")
            run(plugin_chunk(MOD/"plugin_main.lua"), "plugin_main.lua")
            run("load_plugin(getContext(true));assert(FrameLabSnapshot==nil);host=getContext(false)")
            if workshop:
                run("""host.mod_env.modname="workshop-3856217184"
host.injector={DS_LUAJIT_get_workshop_dir=function()return "C:/test/workshop/content/322330/" end}
expected_path="C:/test/workshop/content/322330/3856217184/FrameLabWorld.dll" """)
            else:
                run('expected_path="C:/test/mods/FrameLab/FrameLabWorld.dll"')
            run("load_plugin(host);local q=FrameLabSnapshot;load_plugin(host);assert(q==FrameLabSnapshot)")
            run('assert(FrameLabLoadingStatus()=="offline loading mock")')
            run((MOD/"modmain.lua").read_bytes(),"modmain.lua")
            run((HERE/"logic144.lua").read_bytes(),"logic144.lua")
        finally:close(L)
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for param in ("scripts","output","vm","zig"):
        parser.add_argument("--"+param,type=Path,required=True)
    verify(parser.parse_args())
