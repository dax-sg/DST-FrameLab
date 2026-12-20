"""Differential tests for FrameLab's FindEntity adapter and native leaf guards.
Only a local Windows LuaJIT2 runtime and the indicated game script spans are used."""
import argparse,ctypes as C,hashlib,subprocess,zipfile
from pathlib import Path
from lua_package import plugin_chunk
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
def bind(lib,s,ret,*args):
 f=getattr(lib,s);f.restype=ret;f.argtypes=args;return f
P,I,S=C.c_void_p,C.c_int,C.c_char_p
def build(s,zig,out):
 out=Path(out)
 out.mkdir(exist_ok=True,parents=True)
 dll=out/'ai144.dll'
 subprocess.run([str(zig),'cc','-shared','-DFL_LOCAL_MOD=1','-std=c11','-O3','-fno-strict-aliasing',
     '-ffp-contract=off','-Werror','-Wall','-Wextra','-s','-I',str(s),str(HERE/'ai144.c'),
     str(s/'arena.c'),'-o',str(dll)],check=True,creationflags=subprocess.CREATE_NO_WINDOW)
 return dll
def run(module,runtime,bundle,entry,tests,enabled,prior=False,early=False,setting=None):
 mod=C.CDLL(str(module));vm=C.CDLL(str(runtime))
 start=bind(mod,'ai_init',I,P,P)
 new=bind(vm,'luaL_newstate',P);init=bind(vm,'luaL_openlibs',None,P);close=bind(vm,'lua_close',None,P)
 load=bind(vm,'luaL_loadbuffer',I,P,S,C.c_size_t,S);call=bind(vm,'lua_pcall',I,P,I,I,I)
 err=bind(vm,'lua_tolstring',S,P,I,P)
 L=new()
 assert L
 def ev(buf,name='fixture'):
  if isinstance(buf,str):buf=buf.encode('utf8')
  if load(L,buf,len(buf),name.encode('ascii')) or call(L,0,0,0):
   raise RuntimeError(name+': '+err(L,-1,None).decode('utf8','replace'))
 def part(z,name,a=1,b=None,add=''):
  path='scripts/'+name+'.lua'
  src=z.read(path).decode('utf-8-sig').splitlines(True)
  ev('\n'*(a-1)+''.join(src[a-1:b])+'\n'+add,path)
 def entity_method(z,signature):
  # Keep true source positions for the production LuaJIT shape guard.
  lines=z.read('scripts/entityscript.lua').decode('utf-8-sig').splitlines()
  first,=[i for i,line in enumerate(lines) if line.rstrip()=='function EntityScript:'+signature]
  last=next(i for i in range(first+1,len(lines)) if lines[i].rstrip()=='end')
  part(z,'entityscript',first+1,last+1)
 try:
  if not start(vm._handle,L):raise RuntimeError("unsupported VM")
  init(L)
  ev("jit.on()" if enabled else "jit.off()")
  ev('''GLOBAL=_G;CWD="C:/test/data";TheWorld={ismastersim=true}
TheSim={GetTick=function()return 1 end};FOODGROUP={OMNI="SEEDS"}
function AddSimPostInit(fn)fn()end
EntityScript={}
function EntityScript:AddTag()end
function EntityScript:RemoveTag()end
EntityScript.__index=EntityScript
package.loadlib=function(path,symbol)
  assert(path=="C:/test/mods/FrameLab/FrameLabWorld.dll")
  if symbol=="luaopen_framelab_loading" then
    return function(join,jump,preload,threads,memory,profile)
      assert(join==1 and jump==0 and preload==0 and threads==0 and memory==0 and profile==0)
      return "offline loading mock"
    end
  end
  assert(symbol=="luaopen_framelab_dst")
  return function()return q end
end
function FindEntity(_,_,f)food=f end
function boot()
  load_plugin({is_windows=true,is_client=false,has_luajit=true,mod_env={modname="FrameLab"}})
  assert(FrameLabLoadingStatus()=="offline loading mock")
end''')
  with zipfile.ZipFile(bundle) as z:
   part(z,'class')
   part(z,'components/eater',1,46,'package.loaded["components/eater"]=Eater;EaterClass=Eater')
   ev("Eater=EaterClass")
   part(z,'components/eater',288,302)
   part(z,'components/eater',320,322)
   entity_method(z,'HasTag(tag)')
   entity_method(z,'IsAsleep()')
   part(z,'brain',1,158,'oldBrain=BrainWrangler.Update')
   part(z,'brains/rabbitbrain',29,45,'EatFoodAction({})')
   part(z,'brains/spiderbrain',92,128,'avoid=AcidInfusedSpitter_ShouldRunAway')
   part(z,'simutil',31,42,'stock=FindEntity')
   if not prior and not early and not setting:
    path='scripts/brains/wormbrain.lua'
    body=z.read(path).decode("utf-8-sig")
    start=body.index("local EAT_CANT_TAGS")
    stop=body.index("\nend",body.index("local function EatFoodAction",start))+4
    ev(body[start:stop]+"\nFL7Worm=EatFoodAction",path)
  ev(plugin_chunk(entry),"plugin_main.lua")
  ev(("prior=true;" if prior else "")+("early_change=true;" if early else ""))
  if setting:ev("setting="+repr(setting))
  ev(tests.read_bytes(),tests.name)
  if not prior and not early and not setting:ev((HERE/'worm_food.lua').read_bytes(),'worm_food.lua')
 finally:close(L)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for k in ['scripts','vm','output','zig']:p.add_argument('--'+k,type=Path,required=True)
 args=p.parse_args()
 dll=build(ROOT/'src',args.zig,args.output)
 for enabled in (False,True):
  for setting in ("find","queue","other_queue","off"):
   run(dll,args.vm,args.scripts,ROOT/'localmod/FrameLab/plugin_main.lua',HERE/'ai144.lua',enabled,setting=setting)
  for prior,early in ((True,False),(False,True),(False,False)):
   run(dll,args.vm,args.scripts,ROOT/'localmod/FrameLab/plugin_main.lua',HERE/'ai144.lua',enabled,prior,early)
