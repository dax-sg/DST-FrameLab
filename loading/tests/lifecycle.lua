-- Injected after loading the actual 768736 wrappers and a fresh owner.
post=c.GetPostInitFns
env.arg={}
local original,stock_topology=env.loadfile,env.ReconstructTopology
local function untouched()
    assert(env.loadfile==original and env.ReconstructTopology==stock_topology)
    assert(c.GetPostInitFns==post and env.EntityScript.AddComponent==original_add)
end
install(768736,query,false)
untouched()
install(768736,query,false,function() error("unavailable") end)
untouched()
install(768736,query,false,function() return false end)
untouched()
local finish
install(768736,query,false,function(cb) finish=cb end)
assert(finish and env.EntityScript.AddComponent~=original_add)
local own,old_post,old_file=env.ReconstructTopology,c.GetPostInitFns,env.loadfile
local transient=debug.getregistry().FrameLabStartupTransientV8
assert(transient[own]==stock_topology and transient[old_post]==post and transient[old_file]==original)
assert(transient[env.EntityScript.AddComponent]==original_add)
local key="PrefabPostInit"
local function read()return manager:GetPostInitFns(key,"oak") end
assert(#read()==0 and #read()==0)
a.postinitfns[key].oak={function()return 1 end,function()return 2 end}
b.postinitfns[key]={oak={function()return 3 end}}
local list=read()
assert(#list==3 and list[1]()==1 and list[2]()==2 and list[3]()==3)
assert(env.FrameLabStartupStats().handlers==1)
assert(list~=read() and list[1]~=read()[1])
-- Two enabled entries of the same name still use the first mod twice.
manager.enabledmods[2],b.modname="a","a"
assert(#read()==4)
manager.enabledmods[2],b.modname="b","b"
b.postinitfns[key].oak=nil
assert(#read()==2)
a.postinitfns[key].oak=nil
assert(#read()==0)
-- A late replacement may bypass our topology or retain a reference to us.
local later=function(...)return stock_topology(...)end
local late_post=function(...)return old_post(...)end
local late_file=function(...)return old_file(...)end
env.ReconstructTopology,c.GetPostInitFns,env.loadfile=later,late_post,late_file
env.POPULATING=false
finish()
finish()
assert(debug.getregistry().FrameLabStartupTransientV8==nil)
local state=env.FrameLabStartupStats()
assert(state.finished and state.boundary=="sim" and state.closed and state.restore_errors==0)
assert(env.ReconstructTopology==later and c.GetPostInitFns==late_post and env.loadfile==late_file)
assert(env.EntityScript.RegisterComponentActions==original_actions and env.EntityScript.AddComponent==original_add)
assert(env.Sim.LoadPrefabs==original_sim and env.EntityScript.SetPersistData==original_set)
env.POPULATING=true
assert(#read()==0)
pcall(own,{nodes={}})
pcall(late_file,"prefabs/absent")
local last=env.FrameLabStartupStats()
assert(last.plans==state.plans and last.graphs==state.graphs and last.prefabs==state.prefabs)
print("P6 lifecycle OK",jit.status() and "on" or "off","live handlers",state.handlers,"restore errors",state.restore_errors)
