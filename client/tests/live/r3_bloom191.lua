-- Optional follow-up to r3_short.lua on a disposable offline client only.
-- No input events, saves, fabricated counters, or user preference writes.
local G,player,done=...
local fmt=G.string.format
local function emit(text) G.print("[OB191] "..text) end
local take=G.rawget(G,"FrameLabSnapshot")
local control=G.rawget(G,"FrameLabRenderControl")
local tween=G.rawget(G,"DST_ANIMATION_TWEEN")
local cam,fx=G.TheCamera,G.PostProcessor
if not (take and control and tween and tween.GetStats and cam and fx and control(true)) then
    emit("FAIL missing dependencies")
    return done(false)
end
local initial=take()
if not (initial.bloom and initial.bloom.attached and initial.bloom.source=="AnimRender"
        and initial.high_view_bloom==2 and fx:IsBloomEnabled() and initial.r3.installed
        and initial.compatibility.native_build==11500 and not initial.compatibility.restart_required) then
    emit("FAIL incorrect setup")
    return done(false)
end
local api=G.getmetatable(fx).__index
local pass,pref=api.EnablePostProcessEffect,api.SetBloomEnabled
local paused,resumed,writes=0,0,0
local actors={}
local olddistance=cam.distancetarget or 30
local function watch(self,id,on,...)
    if self==fx and id==G.PostProcessorEffects.Bloom then
        if on then resumed=resumed+1 else paused=paused+1 end
    end
    return pass(self,id,on,...)
end
local function setting(self,...)
    if self==fx then writes=writes+1 end
    return pref(self,...)
end
api.EnablePostProcessEffect=watch
api.SetBloomEnabled=setting
local function finish(ok)
    if api.EnablePostProcessEffect==watch then api.EnablePostProcessEffect=pass end
    if api.SetBloomEnabled==setting then api.SetBloomEnabled=pref end
    for _,e in G.ipairs(actors) do if e:IsValid() then e:Remove() end end
    cam:SetDistance(olddistance)
    emit(fmt("%s paused=%d restored=%d preference_writes=%d",ok and "PASS" or "FAIL",paused,resumed,writes))
    done(ok)
end
local function read(tag)
    local s=take()
    local ob=s.bloom
    emit(fmt("%s jit=%s source=%s distance=%.1f hz=%.2f draws=%.2f held=%s changes=%d enabled=%s q75=%.0f skipped=%.0f",
        tag,G.tostring(s.jit),ob.source,ob.distance,ob.wall_hz,ob.anim_draws,
        G.tostring(ob.held),ob.changes,G.tostring(fx:IsBloomEnabled()),s[75]-initial[75],s[7]))
    return s
end
local x,_,z=player.Transform:GetWorldPosition()
cam:SetDistance(90)
for i=0,2099 do
    local e=G.CreateEntity()
    e.entity:AddTransform()
    e.entity:AddAnimState()
    e.entity:SetCanSleep(false)
    e.persists=false
    local a,b=(i%50-24.5)*.32,(G.math.floor(i/50)-20.5)*.32
    e.Transform:SetPosition(x+.7071*(a+b),0,z+.7071*(b-a))
    e.AnimState:SetBank("butterfly")
    e.AnimState:SetBuild("butterfly_basic")
    e.AnimState:PlayAnimation("idle_flight_loop",true)
    if i%37==0 then e.AnimState:SetBloomEffectHandle("shaders/anim.ksh") end
    actors[#actors+1]=e
end
local first=tween.GetStats()
player:DoStaticTaskInTime(3,function() read("measuring") end)
player:DoStaticTaskInTime(6.5,function()
    local s=read("high")
    local last=tween.GetStats()
    local frames=last.interpolated_frames-first.interpolated_frames
    local merged=s.r3.batches-initial.r3.batches
    local saved=s.r3.saved-initial.r3.saved
    emit(fmt("actors=%d interp=%.0f batches=%.0f saved=%.0f failures=%.0f",#actors,frames,merged,saved,s.r3.failures))
    local ok=s.bloom.held and s.bloom.changes==1 and paused==1 and resumed==0 and writes==0
        and s.r3.status==3 and s.r3.failures==0 and frames>0 and merged>0 and saved>0
        and s[75]==initial[75] and s[7]==0 and last.enabled and last.installed
    cam:SetDistance(30)
    player:DoStaticTaskInTime(2,function()
        local n=read("near")
        finish(ok and n.bloom.changes==2 and not n.bloom.held and n.bloom.distance<56
            and fx:IsBloomEnabled() and paused==1 and resumed==1 and writes==0 and n[7]==0)
    end)
end)
