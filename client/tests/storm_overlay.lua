-- Client-only sandbox using the actual modmain, no simulated network traffic.
local g=setmetatable({APP_VERSION="768736",STORM_TYPES={SANDSTORM=1,MOONSTORM=2},
    TheFrontEnd={GetFadeLevel=function()return 1 end}},{__index=_G})
local attach
local env={GLOBAL=g,AddClassPostConstruct=function(key,fn)
    assert(key=="widgets/moonstormover")
    attach=fn
end}
setfenv(assert(loadfile("localmod/FrameLabClient/modmain.lua")),env)()
local ev,job,starts,writes={},nil,0,0
local inst={ListenForEvent=function(_,k,f)ev[k]=f end,DoPeriodicTask=function(_,dt,f)
    assert(dt==.5 and not job)
    job=f starts=starts+1
    return {Cancel=function()job=nil end}
end}
local function fade(self,n,instant)
    assert(instant)
    self.fadeto=n writes=writes+1
end
local a,b={fadeto=0,FadeTo=fade},{inst=inst,fadeto=0,FadeTo=fade}
local levels={0,0}
local p={HUD={sandover=a,moonstormover=b},GetStormLevel=function(_,k)return levels[k] end}
g.ThePlayer=p
attach(b,p)
assert(not job)
a.fadeto=.5 levels[1]=.5
ev.stormlevel(p,{level=.5})
ev.stormlevel(p,{level=.5})
job() assert(starts==1 and writes==0)
levels={0,.5}
job() job() assert(a.fadeto==0 and b.fadeto==.5 and writes==2)
levels={.5,0}
job() assert(a.fadeto==.5 and b.fadeto==0 and writes==4)
levels={0,.25}
job() assert(writes==4)
ev.stormlevel(p,{level=0}) assert(not job)
ev.stormlevel(p,{level=.25})
g.ThePlayer={} job() assert(not job and writes==4)
g.ThePlayer=p
ev.stormlevel(p,{level=.25})
local retired=job
ev.stormlevel(p,{level=0})
ev.stormlevel(p,{level=.5})
local current=job
levels={0,0}
retired()
assert(job==current,"late storm tick cancelled the replacement")
ev.onremove()
assert(not job)
ev.stormlevel(p,{level=.25})
assert(not job,"removed widget armed a task")
-- An inline scheduler may stop a check before returning the handle.
local cancelled,cb=0,nil
local extra={inst=inst}
function inst:DoPeriodicTask(_,f)
    cb=f
    f()
    return {Cancel=function() cancelled=cancelled+1 end}
end
attach(extra,p)
ev.stormlevel(p,{level=.25})
assert(cancelled==1,"inline task leaked its handle")
cb()
ev.onremove()
assert(cancelled==1,"late cancellation")
local old=p.GetStormLevel
p.GetStormLevel=function()error("missing player component")end
assert(pcall(attach,{inst=inst},p),"storm reader broke HUD construction")
p.GetStormLevel=old
print("P16 storm overlay: both directions, intensity, duplicate, owner and detach OK")
