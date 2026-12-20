-- Private fixture only. Call after the local player gets a HUD in an
-- offline test world. No replicated entities, simulation AI, or saves.
local G,inst,done=...
local fmt=G.string.format
local function emit(s) G.print("[R3TEST] "..s) end
local snapshot=G.rawget(G,"FrameLabSnapshot")
local mode=G.rawget(G,"FrameLabRenderControl")
local tween=G.rawget(G,"DST_ANIMATION_TWEEN")
local actors={}
local function finish(ok,why)
    for _,row in G.ipairs(actors) do if row[1]:IsValid() then row[1]:Remove() end end
    emit((ok and "PASS " or "FAIL ")..why)
    if done then done(ok) end
end
if not snapshot or not mode or not tween or not tween.GetStats then
    return finish(false,"missing client or animation tween")
end
local start=snapshot()
emit(fmt("API v=%s build=%d compat=%d R2=%d old_batch=%d selected=%s installed=%s status=%d loader=%s",
    start.compatibility.version,start.compatibility.native_build,start.compatibility.flags,
    start.mesh_requested,start.batch_mode,G.tostring(start.r3.selected),G.tostring(start.r3.installed),
    start.r3.status,G.tostring(start.loading)))
local tween_status=G.rawget(G,"FrameLabTweenStatus")
emit("TWEEN state="..(tween_status and tween_status() or "missing").." phys_skip_total="..G.tostring(start[7]))
if not start.r3.installed or not start.r3.tween or not start.r3.tween_api or
    start.mesh_requested~=0 or start.batch_mode~=0 or start[7]~=0 then
    return finish(false,"render ownership")
end
local types={
    {"spider","spider_build","walk_loop"},
    {"bee","bee_build","walk_loop"},
    {"frog","frog","idle"},
    {"butterfly","butterfly_basic","idle_flight_loop"},
    {"smallbird","smallbird_basic","walk_loop"},
    {"penguin","penguin_build","idle_loop"},
    {"pigman","pig_build","walk_loop"},
    {"spider","spider_warrior_build","walk_loop"},
}
local x,_,z=inst.Transform:GetWorldPosition()
for i=0,159 do
    local e=G.CreateEntity()
    e.entity:AddTransform()
    e.entity:AddAnimState()
    e.entity:SetCanSleep(false)
    e.persists=false
    local a,b=(i%16-7.5)*.84,(G.math.floor(i/16)-4.5)*.85
    e.Transform:SetPosition(x+.7071*(a+b),0,z+.7071*(b-a))
    e.Transform:SetFourFaced()
    e.Transform:SetRotation(G.math.floor(i/7)%4*90)
    local row=types[1+(i+G.math.floor(i/16))%#types]
    local anim=e.AnimState
    anim:SetBank(row[1])
    anim:SetBuild(row[2])
    anim:PlayAnimation(row[3],true)
    if i%11==4 then anim:SetMultColour(.7,1,.83,1) end
    if i%17==5 then anim:SetAddColour(.1,.04,.05,0) end
    if i%19==0 then anim:SetBloomEffectHandle("shaders/anim.ksh") end
    actors[#actors+1]={e,anim:GetCurrentAnimationFrame(),false}
end
local function check_actors()
    local n,changed,on_screen=0,0,0
    local w,h=G.TheSim:GetScreenSize()
    for _,row in G.ipairs(actors) do
        local e=row[1]
        if e:IsValid() then
            n=n+1
            if e.AnimState:GetCurrentAnimationFrame()~=row[2] then row[3]=true end
            if row[3] then changed=changed+1 end
            local sx,sy=G.TheSim:GetScreenPos(e.Transform:GetWorldPosition())
            if sx and sy and sx>=0 and sx<=w and sy>=0 and sy<=h then on_screen=on_screen+1 end
        end
    end
    emit(fmt("SCENE actors=%d changed=%d onscreen=%d w=%d h=%d",n,changed,on_screen,w,h))
    return n==160 and changed==n and on_screen>=120
end
local loops={false,true,true,false}
local valid=true
local function run(k)
    if k>#loops then
        valid=check_actors() and valid
        return finish(valid,"complete")
    end
    local on=loops[k]
    if not mode(on) then return finish(false,"mode rejected "..k) end
    inst:DoStaticTaskInTime(.65,function()
        local sample=G.rawget(G,"FrameLabTweenSample")
        local initial=sample and sample()
        local before=tween.GetStats()
        local a=snapshot()
        inst:DoStaticTaskInTime(2.1,function()
            local b=snapshot()
            local after=tween.GetStats()
            local joint=sample and sample(initial)
            local frames=b.r3.frames-a.r3.frames
            local ms=b[1]-a[1]
            local msg=fmt("SAMPLE i=%d on=%d status=%d ms=%.3f frames=%d hz=%.2f p50=%.3f p95=%.3f interp=%d elements=%d phys_skip=%d",
                k,on and 1 or 0,b.r3.status,ms,frames,1000*frames/G.math.max(ms,1),
                b.r3.p50_us/1000,b.r3.p95_us/1000,after.interpolated_frames-before.interpolated_frames,
                after.tweened_elements-before.tweened_elements,b[7]-a[7])
            for _,key in G.ipairs({"input","batches","saved","skinned","bloom","multi_texture","multi_material","native","replayed",
                "hits","misses","transparent","failures","unsupported","buffer_fallback","layout_fallback","singles","repeated_geometry",
                "shader_fallback","state_breaks","barriers","source_switches","submit_us","captures","geometry_hits","geometry_misses","masked","stable_state"}) do
                msg=msg..fmt(" %s=%.0f",key,b.r3[key]-a.r3[key])
            end
            emit(msg..fmt(" ram=%.0f slots=%d gles=%s joint=%s",b.r3.cache_bytes,b.r3.slots,
                G.tostring(b.r3.gles),G.tostring(joint and joint.joint_active)))
            valid=check_actors() and valid and frames>0 and ms>0 and before.enabled and after.enabled and
                after.installed and after.interpolated_frames>before.interpolated_frames and
                after.tweened_elements>before.tweened_elements and b.r3.failures==0 and
                b[7]==a[7] and b.r3.requested==on and
                (on and joint and joint.joint_active and b.r3.saved>a.r3.saved and b.r3.batches>a.r3.batches and b.r3.status==3
                or not on and b.r3.saved==a.r3.saved and b.r3.status==1)
            run(k+1)
        end)
    end)
end
inst:DoStaticTaskInTime(1.2,function() check_actors() run(1) end)
