-- Run with LuaJIT from the client or server project. Extract the exact
-- shipping controller. Fake only its game callbacks and native boundary.
local client=arg[1]=="client"
assert(client or arg[1]=="server","specify client or server")
local base=client and "localmod/FrameLabClient/" or "localmod/FrameLab/"
local file=assert(io.open(base.."framelab_runtime.lua","rb"))
local text=file:read("*a")
file:close()
local block=assert(text:match("%-%- BEGIN CPU SPLIT.-%-%- END CPU SPLIT"))
local info={}
setfenv(assert(loadfile(base.."modinfo.lua")),info)()
local count,opts=0,{}
local function check(b,why)
    count=count+1
    assert(b,why)
end
for _,o in ipairs(info.configuration_options) do
    check(not opts[o.name],"duplicate option")
    opts[o.name]=o
end
local option=assert(opts.CpuSplit)
check(option.default==0 and #option.options==2,"opt in")
check(option.options[1].data==0 and option.options[2].data==1,"mode ids")
check((not not info.client_only_mod)==client and info.server_only_mod~=client,"role")
check(not info.all_clients_require_mod,"optional")
if client then
    check(opts.HighViewBloom.default==0 and opts.SceneryMesh.default==2 and opts.AnimationBatch.default==1,"legacy settings")
end

local function sim(mode,version)
    local logs,events={},{}
    local p={userid="offline-player",valid=true}
    function p:IsValid() return self.valid end
    local w={ismastersim=not client}
    local s={world=w,posts=0,calls=0,leaves=0,polls=0,timers=0,logs=logs,events=events,code=1,p=p}
    local g=setmetatable({ThePlayer=client and p or nil,AllPlayers={p},TheWorld=w,TheNet={}}, {__index=_G})
    s.g=g
    s.session="0123456789ABCDEF"
    function g.TheNet:GetSessionIdentifier() if s.fail then error("fake API failure") end return s.session end
    function w:ListenForEvent(evt,cb) check(not events[evt],"duplicate event") events[evt]=cb end
    function w:DoStaticPeriodicTask(delay,cb,start)
        check(delay>=1 and start==0,"rate")
        s.timers=s.timers+1
        s.step=cb
        local task={}
        function task:Cancel() s.cancelled=true end
        return task
    end
    local function query(k,session,uid,...)
        s.calls=s.calls+1
        if k==942 then return version or 1 end
        if k==941 then s.leaves=s.leaves+1 return s.release or 0 end
        check(k==940 and session==s.session and uid==p.userid,"world/player")
        s.polls=s.polls+1
        s.more=select("#",...)
        return s.code
    end
    local owner={}
    if mode~="missing" then
        function owner.GetModConfigData(name,localOnly)
            check(name=="CpuSplit" and localOnly==client,"configuration scope")
            if mode=="error" then error("invalid profile") end
            return mode
        end
    end
    local env={G=g,owner=owner,ctx={is_client=client},q=query,print=function(line) logs[#logs+1]=line end,
        AddSimPostInit=function(cb) s.posts=s.posts+1 s.start=cb end}
    s.state,s.stop,s.resume=setfenv(assert(loadstring(block.."\nreturn function() return cpu_state end, stop_cpu, resume_cpu")),env)()
    return s
end
for _,mode in ipairs({0,2,-1,"1","missing","error",false,true}) do
    local s=sim(mode)
    check(s.state()=="off" and s.calls==0 and s.posts==0 and s.timers==0,"disabled quiet")
end
local missing=sim(nil)
check(missing.state()=="off" and missing.calls==0 and missing.posts==0,"old save")
local bad=sim(1,0)
check(bad.state()=="unavailable" and bad.posts==0,"old DLL")
local wrong=sim(1)
wrong.world.ismastersim=client
wrong.start()
check(wrong.timers==0 and wrong.polls==0,"wrong simulation")
local r=sim(1)
r.world.DoStaticPeriodicTask=nil
r.start()
check(r.state()=="unavailable" and r.timers==0,"missing timer")
local s=sim(1)
check(s.posts==1 and s.timers==0 and s.state()=="idle","menu")
s.start()
s.start()
check(s.timers==1,"one timer")
s.step()
check(s.state()=="waiting" and s.polls==1,"wait")
local n=#s.logs
s.step()
check(#s.logs==n,"no repeated log")
s.code=2
s.step()
check(s.state()=="active","paired")
if client then
    s.events.playerdeactivated(nil,{})
    check(s.state()=="active","different player")
    s.events.playerdeactivated(nil,s.p)
    s.step()
    check(s.state()=="idle","deactivated")
    s.events.playeractivated(nil,s.p)
    check(s.state()=="active","reactivated")
else
    s.g.AllPlayers[2]={userid="other-player",IsValid=s.p.IsValid,valid=true}
    s.step()
    check(s.more==1,"pass all players")
    s.g.AllPlayers={}
    s.events.ms_playerleft()
    check(s.state()=="idle","left")
    s.g.AllPlayers={s.p}
    s.step()
    check(s.state()=="active","rejoin")
end
s.session=""
s.step()
check(s.state()=="idle","no world key")
s.session="ABCDABCDABCDABCD"
s.p.valid=false
s.step()
check(s.state()=="idle","invalid player")
s.p.valid=true
s.step()
check(s.state()=="active","new world")
s.events.onremove()
local calls=s.calls
s.step()
s.events.onremove()
check(s.calls==calls and s.cancelled and s.state()=="idle","release once")
local api=sim(1)
api.start()
api.fail=true
api.step()
check(api.cancelled and api.state()=="unavailable" and api.leaves==1,"API failed")
for code=-7,-1 do
    local e=sim(1)
    e.start()
    e.code=code
    e.step()
    check(e.cancelled and e.leaves==1 and e.state()~="active","native refusal")
end
-- Late callbacks from an abandoned migration must not poll on behalf
-- of the replacement task, even if a rollback reuses the same world.
local rollback=sim(1)
rollback.start()
local late=rollback.step
local row=rollback.stop(rollback.world)
rollback.resume(row)
late()
check(rollback.polls==0,"stale CPU timer survived rollback")
rollback.step()
check(rollback.polls==1,"rollback timer not active")
for _,mode in ipairs({"decline","fail","inline"}) do
    local t=sim(1)
    local callback,cancelled=nil,0
    t.world.DoStaticPeriodicTask=function(_,_,cb)
        callback=cb
        if mode=="fail" then error("scheduler exception") end
        if mode=="inline" then
            t.code=-1
            cb()
            return {Cancel=function()cancelled=cancelled+1 end}
        end
    end
    check(pcall(t.start),"scheduler must not abort world init")
    local polls=t.polls
    callback()
    check(t.polls==polls,"late timer after "..mode)
    if mode=="inline" then
        check(cancelled==1 and t.leaves==1,"released inline task handle")
    else
        check(t.state()=="unavailable" and t.leaves==1,"unavailable scheduler")
    end
end
-- Even a registrar that fails after insertion must not leave an active
-- listener or start a poll. Retry on the same live world remains valid.
for _,fault in ipairs({"throw","refuse","removed","reenter"}) do
    local t=sim(1)
    local w,stale=t.world,{}
    local listen=w.ListenForEvent
    function w:RemoveEventCallback(event,fn)
        if t.events[event]==fn then t.events[event]=nil end
    end
    function w:ListenForEvent(event,fn)
        listen(self,event,fn)
        stale[event]=fn
        if fault=="reenter" and event=="onremove" then
            t.start()
        elseif event==(client and "playerdeactivated" or "ms_playerleft") then
            if fault=="throw" then error("foreign listener") end
            if fault=="refuse" then return false end
            if fault=="removed" then stale.onremove() end
        end
    end
    check(pcall(t.start),"listener registration failure")
    if fault~="reenter" then
        check(t.state()=="unavailable" and not next(t.events) and t.timers==0,"retired setup")
        w.ListenForEvent=listen
        t.start()
        for _,fn in pairs(stale) do fn(w,t.p) end
    end
    check(t.timers==1 and t.polls==0 and not t.cancelled,"stale or duplicate listeners")
    t.step()
    check(t.polls==1 and t.state()=="waiting","retry after listener failure")
end
print("cpu_split "..arg[1].." checks="..count.." ok")
