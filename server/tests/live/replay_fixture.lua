-- Only loaded from replay.py in a disposable offline world.
local G=GLOBAL
local TEST={}
local done=false
local function emit(...) G.print("[FLREPLAY]",...) end
function TEST.Metric(k,v) emit("METRIC",k,G.tostring(v)) end
function TEST.Check(name,ok,detail)
    emit("CHECK",ok and 1 or 0,name,detail==nil and "" or G.tostring(detail))
    return ok
end
function TEST.Equal(name,a,b)
    return TEST.Check(name,a==b,G.tostring(a).." vs "..G.tostring(b))
end
function TEST.Done()
    if not done then done=true emit("DONE") end
end
function TEST.Invalid(msg)
    TEST.Check("invalid scenario",false,msg)
    TEST.Done()
end
local function call(fn)
    if done then return end
    local ok,err=G.pcall(fn)
    if not ok then TEST.Invalid(err) end
end
function TEST.Spawn(name,x,z)
    local e=G.SpawnPrefab(name)
    if e and e.Transform then e.Transform:SetPosition(x,0,z) end
    return e
end
function TEST.After(t,fn)
    G.TheWorld:DoTaskInTime(t,function() call(fn) end)
end
local function scenario()
    local TheWorld=G.TheWorld
    local FRAMES=G.FRAMES
    local math,ipairs,pairs,rawget,type=G.math,G.ipairs,G.pairs,G.rawget,G.type
    local tostring,error,collectgarbage=G.tostring,G.error,G.collectgarbage
    --[[CASE]]
end
AddSimPostInit(function()
    if G.TheWorld and G.TheWorld.ismastersim then TEST.After(1,scenario) end
end)
