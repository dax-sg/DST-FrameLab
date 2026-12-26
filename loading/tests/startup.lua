-- Differential fixture. The runner binds stock functions directly from the local bundle.
local env=setmetatable({debug=debug,package={loaders={1},path="scripts\\?.lua;scriptlibs\\?.lua"},
    MODS_ROOT="../mods/",TheSim={},RequiredFilesForReload={},ModWrangler={},POPULATING=true,
    TILE_SCALE=4,TheWorld={Pathfinder={}},print=function()end}, {__index=_G})
GLOBAL=env
env._G=env
function env.distsq(x,y,a,b)return (x-a)^2+(y-b)^2 end
function env.Lerp(x,y,t)return x+(y-x)*t end
function env.runmodfn(fn) return function(...)return fn(...)end end
local function attach(s,name)setfenv(assert(loadstring(s,name)),env)() end
local detail=0--[[DETAIL]]==1
env.EntityScript={}
env.component_definitions={}
env.debugstack_oneline=function()return "" end
env.Sim={LoadPrefabs=type}
env.TheSim=setmetatable({},{__index=env.Sim})
env.Settings={current_asset_set="BACKEND",current_world_asset="forest"}
env.RECIPE_PREFABS={"craft"}
env.ids={trader=18}
env.extra_ids={}
env.IsConsole=function()return false end
env.ipairs_reverse=function(t)
    local i=#t+1
    return function() i=i-1;if i>0 then return i,t[i] end end
end
-- @STOCK
-- A baseline VM must not heat the same Lua prototype we are measuring.
local oracle=env.ReconstructTopology
-- @ORACLE_COPY
local hits,hit={},nil
function env.kleiloadlua(file,manifest,rel)
    hits[#hits+1]=table.concat({file,manifest or "_",rel},"|")
    if file==hit then return function()return file end end
end
function env.TheSim:GetFileModificationTime(file)
    hits[#hits+1]="stamp:"..file
    return 58
end
debug.getregistry().DSTFastLoadV3=env.kleiloadlua
local c=env.ModWrangler
c.__index=c
local a={modname="a",postinitfns={PrefabPostInit={},ComponentPostInit={}}}
local b={modname="b",postinitfns={}}
local manager=setmetatable({mods={a,b},enabledmods={"a","b"}},c)
env.ModManager=manager
for i=3,18 do
    manager.enabledmods[i]="m"..i
    manager.mods[i]={modname="m"..i,postinitfns={}}
end
local load,post,rebuild=env.loadfile,c.GetPostInitFns,env.ReconstructTopology
local _,edge=debug.getupvalue(rebuild,1)
-- @P2
install(1)
assert(not env.FrameLabStartupStats)
local time=1
local inject_time
local function query(k)
    assert(k==1)
    time=time+.01
    if inject_time then return inject_time(time) end
    return time
end
local original_record=env.SpawnSaveRecord
local original_post=env.EntityScript.LoadPostPass
local original_set=env.EntityScript.SetPersistData
local original_actions=env.EntityScript.RegisterComponentActions
local stock_filter=env.ShouldIgnoreResolve
local original_sim=env.Sim.LoadPrefabs
local original_add=env.EntityScript.AddComponent
local sim
install(768736,query,detail,function(fn) assert(not sim) sim=fn end)
assert(type(sim)=="function")
local first=env.FrameLabStartupStats()
assert(first.lua=="ready" and first.backend=="ready" and first.topology=="ready",table.concat({first.lua,first.backend,first.topology},"/"))
assert(first.boot=="ready" and first.groups==(detail and "ready" or "off") and first.actions=="ready" and
       first.asset_paths=="ready" and first.entities_state==(detail and "ready" or "off"))
-- Test both dedicated and client semantics against the actual stock body.
assert(first.filter=="ready" and env.ShouldIgnoreResolve~=stock_filter)
local cases=0
for _,dedicated in ipairs({false,true}) do
    local checks=0
    env.TheNet={IsDedicated=function()checks=checks+1;return dedicated end}
    for _,suffix in ipairs({"ogv","dyn","fev","fsb","file.dyn","xdyn","pfev","aogv","aogv2","ogg","fooOGV","", "A\0ogv"}) do
        for _,start in ipairs({"","./","x",".","目录/","a\n"}) do
            for _,kind in ipairs({"INV_IMAGE","MINIMAP_IMAGE","PKGREF","ANIM","SOUNDPACKAGE","SOUND","ATLAS",""}) do
                local f=start..suffix
                checks=0
                local expected=stock_filter(f,kind)
                local prior=checks;checks=0
                assert(env.ShouldIgnoreResolve(f,kind)==expected and checks==prior,f.." "..kind)
                cases=cases+1
            end
        end
    end
end
local builtin=string.find
local passed=0
string.find=function(...)passed=passed+1;return builtin(...)end
assert(env.ShouldIgnoreResolve("anim/file.zip","ANIM")==false and passed==4)
string.find=builtin
local odd={find=function(self,pattern) return pattern==".dyn" end}
assert(env.ShouldIgnoreResolve(odd,"PKGREF")==true)
print("P10 verified stock asset decisions",cases)
local assetCalls={}
env.package.assetpath={{path=""},{path="../mods/test\\",manifest="test"}}
env.kleifileexists=function(s,m,rel)
    assetCalls[#assetCalls+1]=s..":"..(m or "_")..":"..(rel or "_")
    return s=="anim/t.zip" or s=="../mods/new/anim/u.zip"
end
assert(env.resolvefilepath("anim/t.zip")=="anim/t.zip")
assert(env.resolvefilepath("anim/t.zip")=="anim/t.zip" and #assetCalls==2)
assert(assetCalls[1]=="../mods/test/anim/t.zip:test:anim/t.zip")
env.package.assetpath[2]={path="../mods/new\\",manifest="new"}
assert(env.resolvefilepath_soft("anim/u.zip")=="../mods/new/anim/u.zip")
assert(env.resolvefilepath_soft("anim/unknown.zip",true,"local/")==nil)
assert(env.TheSim:LoadPrefabs({"forest"})=="table")
assert(env.TheSim:LoadPrefabs(env.RECIPE_PREFABS)=="table")
local effects={}
local function note(x)effects[#effects+1]=x end
local obj=setmetatable({actioncomponents={},components={
    sample={OnLoad=function(_,v)note(v.tag)end,LoadPostPass=function(_,_,v)note(v.tag.." post")end}},
    Transform={SetPosition=function(_,x,y,z)note(x+y+z)end},
    entity={IsValid=function()return true end},
    OnPreLoad=function()note("pre")end,OnLoad=function()note("load")end,
    OnLoadPostPass=function()note("post")end},{__index=env.EntityScript})
env.SpawnPrefab=function(name)note(name);return obj end
obj:RegisterComponentActions("not-an-action")
obj:RegisterComponentActions("trader")
assert(obj.actioncomponents[1]==18)
env.extra_ids.test={custom=76}
obj:RegisterComponentActions("custom")
assert(obj.modactioncomponents.test[1]==76)
local function restore()
    effects={}
    local fresh={}
    local record={prefab="simple",x=3,z=4,id=16,data={sample={tag="ok"}}}
    assert(env.SpawnSaveRecord(record,fresh)==obj)
    assert(fresh[16].entity==obj and fresh[16].data==record.data)
    fresh[16].entity:LoadPostPass(fresh,record.data)
    return table.concat(effects,"/")
end
local trail=restore()
assert(trail=="simple/7/pre/ok/load/ok post/post",trail)
local captured=env.FrameLabStartupStats()
if detail then
assert(captured.entities==1 and captured.loads_data==1 and captured.posts==1 and
       captured.action_empty==1 and captured.loads==2 and captured.paths==2 and captured.prefixes==3)
assert(captured.spawn_ms>captured.data_ms and captured.recipes_ms>0 and captured.world_ms>0)
else
    assert(time==1 and not captured.detailed and captured.loads==0 and captured.spawn_ms==0)
    assert(env.SpawnSaveRecord==original_record and env.Sim.LoadPrefabs==original_sim and
           env.EntityScript.SetPersistData==original_set and env.EntityScript.LoadPostPass==original_post)
end
if detail then
    -- LoadPrefabs is one bracket. SpawnSaveRecord nests SetPersistData, then
    -- LoadPostPass runs separately. Fail both ends of every timed operation.
    local function assets() return env.TheSim:LoadPrefabs({"forest"}) end
    local cases=0
    local function fault(action,expect,count,metric,at,mode)
        local before=env.FrameLabStartupStats()
        local n=0
        inject_time=function(t)
            n=n+1
            if n~=at then return t end
            if mode=="throw" then error("optional FastProfile clock failed") end
            if mode=="nil" then return nil end
            if mode=="invalid" then return "stale" end
            if mode=="nan" then return 0/0 end
            if mode=="backwards" then return 0 end
            return math.huge
        end
        local ok,value=pcall(action)
        inject_time=nil
        assert(n>=at and ok and value==expect,"clock changed stock call "..count.." "..mode.." "..at)
        local after=env.FrameLabStartupStats()
        assert(after[count]==before[count] and after[metric]==before[metric],"invalid interval counted")
        cases=cases+1
    end
    for _,v in ipairs({
        {assets,"table","loads","world_ms",1,2},
        {restore,trail,"entities","spawn_ms",1,4},
        {restore,trail,"loads_data","data_ms",2,3},
        {restore,trail,"posts","post_ms",5,6},
    }) do
        for _,mode in ipairs({"throw","nil","invalid","nan","infinity","backwards"}) do
            if mode~="backwards" then fault(v[1],v[2],v[3],v[4],v[5],mode) end
            fault(v[1],v[2],v[3],v[4],v[6],mode)
        end
    end
    local before=env.FrameLabStartupStats()
    assert(assets()=="table" and restore()==trail)
    local after=env.FrameLabStartupStats()
    for _,field in ipairs({"loads","entities","loads_data","posts"}) do
        assert(after[field]==before[field]+1,"future samples must recover")
    end
    local stock_post=obj.OnLoadPostPass
    obj.OnLoadPostPass=function() error("intentional stock post failure",0) end
    local ok,err=pcall(restore)
    obj.OnLoadPostPass=stock_post
    assert(not ok and err=="intentional stock post failure","stock errors must propagate")
    print("FastProfile clock faults OK",cases)
end
-- A subsequent mod may chain over an owned slot. Never replace its wrapper.
local function other(...)return original_sim(...) end
env.Sim.LoadPrefabs=other
local read=env.loadfile
install(768736)
assert(env.loadfile==read)
-- Test first load, already initialized classes, registration inside constructors,
-- duplicates, changed mod order, a foreign callback owner and deactivation.
assert(first.components=="ready",tostring(first.components))
local function compare_add(fn,mode)
    local seq={}
    local function push(v) seq[#seq+1]=v end
    local function init(instance,self)
        assert(self.components.sample==instance and self.lower_components_shadow.sample==true)
        push("post")
    end
    local function make(self)
        push("ctor")
        if mode=="late" then a.postinitfns.ComponentPostInit.sample={init} end
        return {owner=self}
    end
    env.component_definitions.sample=make
    local x=setmetatable({components={},lower_components_shadow={},
        ReplicateComponent=function()push("replica")end,RegisterComponentActions=function()push("action")end},
        {__index=env.EntityScript})
    if mode=="first" then
        env.component_definitions.sample=nil
        env.require=function(key)
            assert(key=="components/sample")
            push("require")
            return setmetatable({},{__call=function(_,self)return make(self)end})
        end
    end
    if mode=="manager" then
        manager.GetPostInitFns=function()return {init}end
    elseif mode=="off" then
        env.POPULATING=false
    elseif mode=="reverse" then
        manager.enabledmods[1],manager.enabledmods[2]="b","a"
        a.postinitfns.ComponentPostInit.sample={init}
    end
    local cmp=fn(x,"sample")
    assert(cmp==x.components.sample and cmp.owner==x and fn(x,"Sample")==cmp)
    env.POPULATING=true
    manager.enabledmods[1],manager.enabledmods[2]="a","b"
    manager.GetPostInitFns=nil
    a.postinitfns.ComponentPostInit.sample=nil
    return table.concat(seq,"/")
end
local old_restores=env.FrameLabStartupStats().restores
for _,mode in ipairs({"first","ordinary","late","manager","reverse","off"}) do
    assert(compare_add(original_add,mode)==compare_add(env.EntityScript.AddComponent,mode),mode)
end
assert(env.FrameLabStartupStats().component_empty==1)
-- A mod can replace the entire library after startup hooks are installed.
do
    local old=rawget(env,"string")
    local lower,paths=0,0
    env.string=setmetatable({
        lower=function(s) lower=lower+1;return string.lower(s) end,
        gsub=function(...) paths=paths+1;return string.gsub(...) end,
    },{__index=string})
    compare_add(original_add,"ordinary")
    local expected=lower
    lower=0
    compare_add(env.EntityScript.AddComponent,"ordinary")
    assert(expected>0 and lower==expected,"late string.lower replacement")
    env.resolvefilepath_soft("anim/late-path.zip")
    assert(paths>0,"late string.gsub replacement")
    env.string=old
end
local test_restores=env.FrameLabStartupStats().restores-old_restores
local original=env.package.path
local modded="../mods/workshop-2323\\scripts\\?.lua;../mods/a\\scripts\\?.lua;"..original
local count=0
local function trial(name,path,where)
    local function call(fn)
        hits={};hit=where
        env.RequiredFilesForReload={}
        env.package.path=path
        local result=fn(name)
        if where then assert(env.RequiredFilesForReload[where]==58) end
        return table.concat(hits,","),type(result)=="function" and result() or result
    end
    local l1,r1=call(load)
    local l2,r2=call(read)
    assert(l1==l2,l1.." <> "..l2)
    assert(r1==r2,tostring(r1).." <> "..tostring(r2))
    count=count+1
end
trial("prefabs/tree",modded,"scripts/prefabs/tree.lua")
trial("prefabs/tree",modded,"../mods/a/scripts/prefabs/tree.lua")
trial("prefabs/tree",modded,"../mods/workshop-2323/scripts/prefabs/tree.lua")
trial("prefabs/tree",original,"scripts/prefabs/tree.lua")
for _,path in ipairs({modded,original,"alternate/?.lua;"..original,"","../mods/other mod\\scripts\\?.lua;"..original}) do
    for _,name in ipairs({"prefabs/missing","prefabs/abc","prefabs/a.lua","prefabs/alua","scripts/prefabs/abc","other.x","prefabs/a/b"}) do
        trial(name,path)
    end
end
env.package.path=original
hit="scripts/prefabs/tree.lua"
assert(read("prefabs/tree")~=read("prefabs/tree"))
local replacement=env.kleiloadlua
env.kleiloadlua=function(...)return replacement(...)end
local before=env.FrameLabStartupStats().files
trial("prefabs/tree",modded,"scripts/prefabs/tree.lua")
assert(env.FrameLabStartupStats().files==before)
local _kleiloadlua=replacement
local wrapped=0
env.kleiloadlua=function(...)wrapped=wrapped+1;return _kleiloadlua(...)end
trial("prefabs/tree",modded,"scripts/prefabs/tree.lua")
assert(wrapped==6 and env.FrameLabStartupStats().files==before+1)
env.kleiloadlua=replacement
local function row(t,k)return manager:GetPostInitFns(t,k)end
local t="PrefabPostInit"
local list=row(t,"oak")
assert(#list==0 and list~=row(t,"oak"))
assert(#row("ComponentPostInit","loot")==0 and #row("PrefabPostInitAny")==0)
a.postinitfns[t].oak={function()return "1" end}
b.postinitfns[t]={oak={function()return "2" end}}
local f=row(t,"oak")
assert(#f==2 and f[1]()=="1" and f[2]()=="2")
manager.enabledmods={"b","a"}
assert(row(t,"oak")[1]()=="2")
manager.enabledmods={"a","b"}
manager.GetMod=function()return b end
assert(row(t,"oak")[1]()=="2")
manager.GetMod=nil
b.postinitfns.PrefabPostInitAny={function()return 3 end}
assert(row("PrefabPostInitAny")[1]()==3)
b.postinitfns=setmetatable({},{__index=function()return {oak={function()return 9 end}}end})
assert(row(t,"oak")[2]()==9)
local function eq(x,y)
    if type(x)~="table" then assert(x==y);return end
    assert(type(y)=="table")
    for k,v in pairs(x) do eq(v,y[k]) end
    for k in pairs(y) do assert(x[k]~=nil) end
end
local function grid(n)
    local nodes={}
    for i=0,n-1 do
        for j=0,n-1 do
            local x,z=i*8,j*8
            nodes[#nodes+1]={x=x+4,y=z+4,poly={{x,z},{x+8,z},{x+8,z+8},{x,z+8}}}
        end
    end
    return {nodes=nodes}
end
local calls,mode={},0
function env.TheWorld.Pathfinder:IsClear(x,y,z,a,b,c,caps)
    assert(caps.ignorewalls and caps.ignorecreep)
    calls[#calls+1]={x,y,z,a,b,c}
    if mode=="error" then error("path-failed") end
    return #calls%3<mode
end
local rays=0
for _,n in ipairs({2,4,13,24}) do
    for rate=0,3 do
        mode=rate
        local s1,s2=grid(n),grid(n)
        calls={}
        oracle(s1)
        local expected=calls
        calls={}
        env.ReconstructTopology(s2)
        eq(s1,s2);eq(expected,calls)
        rays=rays+#calls
    end
end
mode="error"
local ok,err=pcall(env.ReconstructTopology,grid(4))
assert(not ok and tostring(err):find("path%-failed") and select(2,debug.getupvalue(rebuild,1))==edge)
mode=1
for i=18,3,-1 do manager.mods[i]=nil end
assert(row(t,"oak")[1]()=="1")
assert(manager.GetPostInitFns==post and env.FrameLabStartupStats().boundary=="error")
sim()
assert(env.ShouldIgnoreResolve==stock_filter)
assert(env.loadfile==load and env.ReconstructTopology==rebuild)
env.POPULATING=false
local last=env.FrameLabStartupStats()
env.ReconstructTopology(grid(5))
assert(last.graphs==env.FrameLabStartupStats().graphs and last.graphs==13 and last.pruned>0)
last.files=-1
assert(env.FrameLabStartupStats().files>=6 and last.prefabs==2 and last.restores==2+test_restores)
print("P4 OK",detail and "detail" or "normal",jit.status() and "on" or "off","routes",count,"grids",16,"rays",rays,"indexed",last.pruned)
assert(env.SpawnSaveRecord==original_record and env.EntityScript.LoadPostPass==original_post)
assert(env.EntityScript.SetPersistData==original_set and env.EntityScript.RegisterComponentActions==original_actions)
assert(env.EntityScript.AddComponent==original_add)
assert(env.Sim.LoadPrefabs==other and last.closed and last.restore_errors==0)
assert(restore()==trail and env.FrameLabStartupStats().entities==last.entities)
print("P4 scopes OK",trail,"actions",last.action_empty,"assets",last.paths,"releases",last.restore_errors)

-- P5 runs a server-only scope. Use the actual stock routines from scripts.zip.
do
    local state=setmetatable({EntityScript={},Ents={},POPULATING=true,TheSim={},debug=debug,
         TrySpawnServerPooledFx=function()end,IsItemId=function(k)return k=="valid" end}, {__index=_G})
    state._G=state
    local function attach(text,name)
        setfenv(assert(loadstring(text,name)),state)()
    end
    -- @P5STOCK
    local function install(ready,register,clock)
        local fn=assert(loadstring([====[
-- @P5MODULE
]====]))
        setfenv(fn,{GLOBAL=state})
        local ticks,done=0
        fn()(clock or function()ticks=ticks+1;return ticks end,register or function(f)done=f end,ready)
        return done
    end
    local cls=state.EntityScript
    local spawn,listener,original_post,record=state.SpawnPrefab,cls.ListenForEvent,cls.LoadPostPass,state.SpawnSaveRecord
    local _,add=debug.getupvalue(listener,1)
    local calls={}
    local function t(v)calls[#calls+1]=v end
    local function entity()
        return setmetatable({components={},entity={IsValid=function()return true end},
            Transform={SetPosition=function(_,x,y,z)t(x+y+z)end},
            OnLoad=function()t("load")end,OnLoadPostPass=function()t("post")end},{__index=cls})
    end
    local player,source=entity(),entity()
    state.Ents[1]=player
    state.print=function()end
    function state.TheSim:SpawnPrefab(name,skin,id,creator,custom)
        t(name..":"..tostring(skin)..":"..tostring(id)..":"..tostring(creator)..":"..tostring(custom))
        return 1
    end
    local function cases()
        local list={}
        calls={}
        for _,v in ipairs({{"tree"},{"foo/bar"},{"path/to/b","valid"},{"a","bad"},{"a",false}}) do
            assert(state.SpawnSaveRecord({prefab=v[1],skinname=v[2],id=17,x=1,y=2,z=3},list)==player)
            assert(list[17].entity==player)
        end
        local pool=state.TrySpawnServerPooledFx
        state.TrySpawnServerPooledFx=function()return source end
        assert(state.SpawnPrefab("a")==source)
        state.TrySpawnServerPooledFx=pool
        assert(state.SpawnPrefab("pine",nil,4,5,6)==player)
        local a,b=entity(),entity()
        local function cb() t("first") end
        local function second() t("second") end
        a:ListenForEvent("test",cb,source)
        a:ListenForEvent("test",second,source)
        a:ListenForEvent("test",cb,source)
        b:ListenForEvent("test",cb,source)
        assert(source.event_listeners.test[a]~=a.event_listening.test[source])
        assert(source.event_listeners.test[b][1]==cb and #source.event_listeners.test[a]==3)
        for i,fn in ipairs(source.event_listeners.test[a]) do
            assert(fn==a.event_listening.test[source][i]);fn()
        end
        local proxy=setmetatable({},{__index=function()t("meta")end})
        a.event_listeners=proxy
        a:ListenForEvent("evt",cb)
        assert(proxy.evt[a][1]==cb)
        source.event_listeners=nil
        player:LoadPostPass(list,nil)
        return table.concat(calls,"/")
    end
    local expected=cases()
    local packs=0
    for _,kind in ipairs({"refused","inline"}) do
        local late
        install(nil,function(fn)
            late=fn
            if kind=="refused" then return false end
            fn()
        end)
        assert(state.SpawnSaveRecord==record,"population wrapper after "..kind.." registration")
        late()
        assert(state.SpawnSaveRecord==record and cls.LoadPostPass==original_post)
    end
    for _,bad in ipairs({1,2}) do
        local reads=0
        local end_scope=install(nil,nil,function()
            reads=reads+1
            if reads==bad then error("optional timer failed") end
            return reads
        end)
        local ok,out=pcall(cases)
        assert(ok and out==expected,"population clock blocked stock world restoration")
        end_scope()
        assert(cls.LoadPostPass==original_post and state.SpawnPrefab==spawn and
            select(2,debug.getupvalue(listener,1))==add,"population hooks leaked")
    end
    local done=assert(install(function()packs=packs+1 end))
    assert(packs==0 and state.SpawnSaveRecord~=record)
    assert(cases()==expected)
    assert(state.SpawnSaveRecord==record and cls.LoadPostPass==original_post and state.SpawnPrefab==spawn)
    assert(select(2,debug.getupvalue(listener,1))==add)
    done()
    assert(packs==1)
    done=install(function()packs=packs+1;error("optional pack refused")end)
    state.POPULATING=false
    assert(cases()==expected and state.SpawnPrefab==spawn)
    assert(packs==1)
    state.POPULATING=true
    state.SpawnSaveRecord({prefab="abc"},{})
    assert(packs==2)
    assert(state.SpawnPrefab~=spawn and select(2,debug.getupvalue(listener,1))~=add)
    local external=function()return "external" end
    state.SpawnPrefab=external
    done()
    assert(state.SpawnPrefab==external and cls.LoadPostPass==original_post and select(2,debug.getupvalue(listener,1))==add)
    print("P5 population OK stock effects, paths, skin, pooling, duplicate listeners, metatables and teardown")
end
