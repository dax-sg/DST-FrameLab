"""Win64 in-memory regression for DST 768513. Never reads or runs user saves.
Pass the scripts.zip and the standard 3.7.0 lua51DS.dll.pkg from the game.
"""
import argparse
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
verify(args.scripts,'8148f737cd9d55018de3008fba8fd1c27fd0337e8c152a7c945472e318805590')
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


def script(name,i,j):
    return '\n'*(i-1)+'\n'.join(lines(name)[i-1:j])+'\n'
init="""GLOBAL=_G
local function NoLog(...) end
function GetTableSize(t) local n=0 for _ in pairs(t) do n=n+1 end return n end
ShardIndex={}
SaveIndex={}
SaveGameIndex=SaveIndex
ShardGameIndex=ShardIndex
function ShardIndex:GetSession() return "fixture" end
function ShardIndex:GetServerData() return {} end
function ShardIndex:GetSlot() return 1 end
function SaveIndex:GetSlotServerData() return {use_cluster_path=true} end
SaveIndex.data={slots={{session_id="fixture"}}}
TheNet={}
function TheNet:IsDedicated() return DEDICATED end
function TheNet:GetIsClient() return not DEDICATED end
function TheNet:GetWorldSessionFile() return "isolated" end
function TheNet:GetWorldSessionFileInClusterSlot() return "fixture" end
TheSim={}
function TheSim:GetPersistentString(file,cb) pending=cb end
function TheSim:GetPersistentStringInClusterSlot(slot,shard,file,cb) pending=cb end
local shard,legacy,reader=...
assert(loadstring(shard,"@scripts/shardindex.lua"))()
assert(loadstring(legacy,"@scripts/saveindex.lua"))()
install=assert(loadstring(reader,"@mods/FrameLab/framelab_world.lua"))()
""" 
reader=(p/'loading/scripts/framelab_world.lua').read_bytes()
def boot(L):
    run(L,script('util',784,804)+init,script("shardindex",196,244),script("saveindex",301,347),reader)
boot(L)

def augmented(src):
    first=b'tablefunctions["map_fn"] = function()\nreturn {'
    assert src.count(first)==1
    points=b''.join((b'{%d,%d},'%((i*19)%512,(i*37)%512)) for i in range(1,70001))
    values=b''.join(b'%d,'%((i*11)%23) for i in range(1,101))*6500
    rows=b''.join(b'{id=%d,x=%d.25,z=-%d.5,flag=%s,name="%s"},'%(i,i,i,b'true' if i%2==0 else b'false',b'cave,{rock},frame/'*11) for i in range(1,80001))
    # Preserve all original sections. QA metadata is not an 80,000-prefab spawn request.
    data=b'flqa_cells={'+values+b'},flqa_points={'+points+b'},flqa_records={'+rows+b'},'
    return src.replace(first,first+data,1)

compare=r"""-- Run with a fresh VM, extracted game callbacks and only isolated fixtures.
local function deep(left,right)
    assert(type(left)==type(right),"type mismatch")
    if type(left)~="table" then
        assert(left==right,"value mismatch")
        return 1
    end
    local count=0
    for k,v in pairs(left) do count=count+deep(v,right[k]) end
    for k in pairs(right) do assert(left[k]~=nil,"extra key") end
    return count
end
local function deliver(s,method,expected)
    local calls,result=0
    local function recv(t) calls=calls+1;result=t end
    pending=nil
    if method=="legacy" then SaveIndex:GetSaveData(1,recv)
    elseif method=="slot" then ShardIndex:GetSaveData(recv)
    else ShardIndex:GetSaveDataFile("local",recv) end
    assert(type(pending)=="function" and calls==0)
    local good,why=pcall(pending,true,s)
    if expected then assert(good and calls==1 and result,"missed callback "..tostring(why))
    else assert(not good and calls==0,"failed reads must never dispatch") end
    return result
end
local function reference(s)
    local real=RunInSandbox
    local ok,expected=real(s)
    assert(ok and expected.map)
    local function limit() return nil,"fixture:1: main function has more than 65536 constants" end
    local normal=deliver(s,"slot",true)
    assert(FrameLabSaveStatus().last.result=="normal")
    deep(expected,normal)
    RunInSandbox=limit
    local r=deliver(s,"legacy",true)
    RunInSandbox=real
    assert(FrameLabSaveStatus().last.result=="recovered")
    return deep(expected,r)
end
local function large(s,realSave,entity)
    local ok,error=RunInSandbox(s)
    assert(ok==nil and error:find("65536 constants",1,true),"no baseline limit")
    local r=deliver(s,"file",true)
    local info=FrameLabSaveStatus()
    assert(info.last.result=="recovered" and info.last.world=="cave")
    local m=r.map
    local a,b,c=m.flqa_cells,m.flqa_points,entity and r.ents.flqa_records or m.flqa_records
    assert(#a==650000 and #b==70000 and #c==80000)
    for i=1,650000 do assert(a[i]==(((i-1)%100+1)*11)%23) end
    for i=1,70000 do assert(b[i][1]==i*19%512 and b[i][2]==i*37%512) end
    local name=string.rep("cave,{rock},frame/",11)
    for i=1,80000 do
        local row=c[i]
        assert(row.id==i and row.x==i+0.25 and row.z==-i-0.5 and row.flag==(i%2==0) and row.name==name)
    end
    m.flqa_cells,m.flqa_points,m.flqa_records=nil,nil,nil
    if entity then r.ents.flqa_records=nil end
    local ref,base=RunInSandbox(realSave)
    assert(ref)
    return deep(base,r),info.last
end
local mode,s,ref=...
if mode=="reference" then return tostring(reference(s)) end
local fields,last=large(s,ref,mode=="entities")
return table.concat({fields,last.bytes,last.fields,last.tables,last.decode_ms,last.ms,last.sections},",")
"""

run(L,'print=function()end;assert(install(1,true));assert(FrameLabSaveStatus().state=="ready")')
pre=b'''local savedata = {}
local tablefunctions = {}
savedata["ents"] = {}
tablefunctions["map_fn"] = function()
return {prefab="cave",width=1,height=1,tiles="original",topology={}}
end
savedata["map"] = tablefunctions["map_fn"]()
return savedata
'''
print('original scalars:',run(L,compare,'reference',pre))
b=augmented(pre)
for mode in ['large','entities']:
    if mode=='entities':
        start=b'flqa_records='
        idx=b.index(start)
        end=b.index(b'},},',idx)+3
        rows=b[idx+len(start):end]
        assert rows.startswith(b'{{') and rows.endswith(b'},}')
        b=b[:idx]+b[end+1:]
        marker=b'savedata["ents"] = {}\n'
        b=b.replace(marker,marker+b'tablefunctions["ents_flqa_records_fn"] = function()\nreturn '+rows+b'\nend\nsavedata["ents"]["flqa_records"] = tablefunctions["ents_flqa_records_fn"]()\n',1)
    print(mode,run(L,compare,mode,b,pre))
packet=augmented(pre).split(b'function()\nreturn ',1)[1].split(b'\nend\n')[0]
def net(m):
    return b'return {ents={},map='+m.replace(b'tiles="original"',b'tiles="",tiledata="VlJTTgABAAAAAAA=",nodeidtilemap="VlJTTgABAAAAAAA="')+b'}'
normal=pre.split(b'function()\nreturn ',1)[1].split(b'\nend\n')[0]
run(L,'DSTFastJump={FrameLabOwner="framelab.windows.v6",Status=function() return "reading" end}')
print('network',run(L,compare,'network',net(packet),net(normal)))
run(L,'local a=FrameLabSaveStatus();assert(a.last.network_layers and a.last.jump and a.failed==0)')
close(L)
z.close()
print('PASS: normal, 650000 cells, 70000 pairs, 80000 records, entity groups, network layers')
