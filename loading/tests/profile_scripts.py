"""Optional Win64 offline timing model for 768736, with a separate Lua state.
Pass --scripts scripts.zip and --vm lua51DS.dll from the supported 3.7.0 build.
No game is launched. Engine APIs and user mods are absent or mocked, the JIT
compiler is disabled, and this cannot be used to estimate in-game runtime.
"""
import argparse, json
from pathlib import Path
import ctypes as ct, os, hashlib, zipfile
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--scripts',type=Path,required=True)
parser.add_argument('--vm',type=Path,required=True)
args=parser.parse_args()
p=Path(__file__).resolve().parents[2]
vm=args.vm.resolve(strict=True)
def verify(f,expected):
    if hashlib.sha256(f.read_bytes()).hexdigest()!=expected:
        raise ValueError('Unexpected input build: '+f.name)
verify(vm,'ffbae9249b1625f3407b8accc42a30b83f781cd94423eceed0c6af58a4cbfd80')
manifest=json.loads((p/'profiles/manifest.json').read_text('utf-8'))
script_hash=hashlib.sha256(args.scripts.read_bytes()).hexdigest()
supported=[v for v in ('768736',) if script_hash in manifest[v]['scripts_sha256']]
if not supported:raise ValueError('Unreviewed script archive')
print('Scripts',supported,script_hash)
z=zipfile.ZipFile(args.scripts)
def lines(name):
    return z.read('scripts/'+name+'.lua').decode('utf-8-sig').splitlines()
with os.add_dll_directory(str(vm.parent)):
    lib=ct.CDLL(str(vm))
P, S, I, Z=ct.c_void_p, ct.c_char_p, ct.c_int, ct.c_size_t
def bind(name, restype, *args):
    fn=getattr(lib,name);fn.restype=restype;fn.argtypes=list(args)
    return fn
create=bind("luaL_newstate",P)
openlibs=bind("luaL_openlibs",None,P)
close=bind("lua_close",None,P)
load=bind("luaL_loadbuffer",I,P,S,Z,S)
call=bind("lua_pcall",I,P,I,I,I)
tostring=bind("lua_tolstring",P,P,I,ct.POINTER(Z))
reset=bind("lua_settop",None,P,I)
push=bind("lua_pushlstring",None,P,S,Z)
def get(L,idx):
    n=Z()
    b=tostring(L,idx,ct.byref(n))
    return ct.string_at(b,n.value) if b else b''
def run(L,src,*args):
    if isinstance(src,str):src=src.encode()
    reset(L,0)
    rc=load(L,src,len(src),b'=test')
    if not rc:
        for a in args:
            if isinstance(a,str):a=a.encode()
            push(L,a,len(a))
        rc=call(L,len(args),1,0)
    result=get(L,-1)
    reset(L,0)
    if rc:raise ValueError((rc,result.decode('utf-8','replace')[:250]))
    return result
def fresh():
    L=create()
    if not L:raise MemoryError()
    openlibs(L)
    return L
L=fresh()

# Re-run a limited set of stock script bodies with no game objects, UGC or device access.
# The VM and bundle guards match the native save tests. No bytecode output, save access or game launch.
import time
def stage(name):
    src=z.read("scripts/"+name+".lua").decode("utf-8-sig").encode()
    label=("@scripts/"+name+".lua").encode()
    reset(L,0)
    t=time.perf_counter_ns()
    rc=load(L,src,len(src),label)
    loaded=time.perf_counter_ns()
    if rc==0:
        rc=call(L,0,1,0)
    end=time.perf_counter_ns()
    if rc:
        raise ValueError((name,get(L,-1).decode("utf-8","replace")[:144]))
    if name=="techtree":
        bind("lua_setfield",None,P,I,S)(L,-10002,b"__testTech")
    reset(L,0)
    print("%-18s %10d %9.3f %9.3f"%(name,len(src),(loaded-t)/1e6,(end-loaded)/1e6))
try:
    run(L,r"""
    if jit then jit.off() end
    local function names() return setmetatable({},{__index=function(t,k) rawset(t,k,k);return k end}) end
    local function tree() return setmetatable({},{__index=function(t,k)local x=tree();rawset(t,k,x);return x end})end
    function table.invert(t)local out={} for k,v in pairs(t) do out[v]=k end return out end
    STRINGS=tree()
    TECH=setmetatable({},{__index=function(t,k)local x={};rawset(t,k,x);return x end})
    CHARACTER_INGREDIENT=names();TECH_INGREDIENT=names();BUILDMODE=names()
    STRINGS.UI.CRAFTING_STATION_FILTERS=names()
    TUNING=setmetatable({},{__index=function()return 5 end})
    WORLD_TILES=names(); RECIPETABS=names(); TUNING.BOAT={};TUNING.SHADOWWAXWELL_SANITY_PENALTY=setmetatable({},{__index=function()return 5 end})
    NUM_TEASHOP_LEVELS=3; NUM_HALLOWEEN_PUMPKINCARVERS=3; DEGREES=math.pi/180
    function require(name)
        if name=="techtree" then return __testTech end
        if name=="recipes_filter" and not CRAFTING_FILTERS then error("need filters")end
        return {}
    end
    function resolvefilepath(path)return path end
    softresolvefilepath=resolvefilepath
    function IsNotConsole()return true end
    function ValidateLineNumber()end
    function TheSimTime()return 1/30 end
    TheSim={GetTickTime=TheSimTime}
    TheNet={IsDedicated=function()return true end}
    TheInputProxy={GetInputDeviceCount=function()return 1 end}
    SKINUNLOCKS={}
    EXTERNALLY_HANDLED_LIMITED_RECIPES={}
    function DeclareLimitedCraftingRecipe() end
    function GetInventoryItemAtlas()return "mock.xml" end
    function GetStaticTime()return 0 end
    local old=print
    print=function()end
    """)
    run(L,"\n".join(lines("constants")[2125:2144]))
    print("unit                    bytes  parse_ms   body_ms")
    for name in ('class','techtree','recipe','recipes_filter','recipes','brain','emitters','events','input','upsell','stats'):
        stage(name)
    print("registered",run(L,'local n=0 for _ in pairs(AllRecipes) do n=n+1 end return tostring(n)').decode())
finally:
    close(L)
    z.close()
