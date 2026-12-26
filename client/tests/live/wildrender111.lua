-- Run in disposable, offline client fixture only. Use real local entities and
-- actual counters. The independent renderer's stats come from its own log.
local G,inst,done=...
local fmt=G.string.format
local function emit(s) G.print("[FL1111] "..s) end
local snapshot=G.rawget(G,"FrameLabSnapshot")
local mode=G.rawget(G,"FrameLabRenderControl")
local tween=G.rawget(G,"DST_ANIMATION_TWEEN")
local actors={}
local function finish(ok,why)
    for _,row in G.ipairs(actors) do if row[1]:IsValid() then row[1]:Remove() end end
    emit((ok and "PASS " or "FAIL ")..why)
    done(ok)
end
if not snapshot or not mode or not tween or not tween.GetStats then
    return finish(false,"missing FrameLab or DST Animation Tween")
end
local a=snapshot()
local st=G.FrameLabTweenStatus()
local k=a.compatibility
emit(fmt("profile=%d build=%d state=%d native=%s flags=%d renderer=%s source=%s dll=%s tween=%s sites=%d physics_mode=%d",
    k.game_build,k.native_build,a[0],G.tostring(k.native),k.flags,k.render_owner or "?",k.wildrender_source or "?",
    G.tostring(k.wildrender_dll),st,a[15],a[58]))
emit(fmt("r3_selected=%s r3_installed=%s R3=%d R2=%d mesh=%d legacy=%d ob=%d render_fast=%d shader_calls=%d bloom=%d",
    G.tostring(a.r3.selected),G.tostring(a.r3.installed),a.r3.status,a.mesh_requested,a.mesh_option,
    a.batch_mode,a.high_view_bloom,a[68],a[52],a[54]))
emit("ram="..G.tostring(a.loading))
local before=tween.GetStats()
local owner=k.native and k.native_build==11500 and k.game_build==768736 and k.wildrender_dll
    and k.render_deferred and k.wildrender and k.animation_tween and k.animation_tween_api
    and a.r3.selected and not a.r3.installed and a.r3.status==-2 and not mode(true)
    and a.mesh_requested==0 and a.mesh_option==0 and a.batch_mode==0 and a.high_view_bloom==0
    and a[68]==0 and a[73]==0 and a[52]==0 and a[54]==0 and a[58]==0 and not k.restart_required
    and a.loading:find("join=1",1,true) and a.loading:find("layout=layout-768736",1,true)
    and st=="active"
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

local function sample()
    local valid=true
    for i=1,24 do
        -- Empty result on a clean, ordinary zero-allocation query.
        local empty=G.TheSim:FindEntities(x+0.02*i,0,z,2,{"__framelab_isolated_absent"})
        if G.type(empty)~="table" or #empty~=0 then valid=false end
    end
    local tags={}
    for i=1,35 do tags[i]="__framelab_absent_"..i end
    -- More than 32 tags must take the game's original query path.
    local stock=G.TheSim:FindEntities(x,0,z,2,tags)
    valid=valid and G.type(stock)=="table" and #stock==0
    local b=snapshot()
    local after=tween.GetStats()
    local n=after.interpolated_frames-before.interpolated_frames
    local t=after.tweened_elements-before.tweened_elements
    emit(fmt("frames_delta=%d elements_delta=%d queries_delta=%d calls_delta=%d packets_delta=%d skip_total=%d steps_delta=%d saved_r3=%d",
        n,t,b[37]-a[37],b[38]-a[38],b[56]-a[56],b[7],b[2]-a[2],b.r3.saved-a.r3.saved))
    local fast=b.compatibility.fast_queries-k.fast_queries
    local delegated=b.compatibility.stock_query_fallbacks-k.stock_query_fallbacks
    emit(fmt("fast_delta=%d stock_delta=%d direct_delta=%d allocation_delegate=%s retries=%d query_values=%s",
        fast,delegated,b[40]-a[40],G.tostring(b.compatibility.game_managed_allocations),k.fallback_count,G.tostring(valid)))
    local diag=G.rawget(G,"FrameLabLoadingDiagnostics")
    if diag then
        local ok,info=G.pcall(diag)
        if ok and G.type(info)=="table" then
            local list={}
            for key,val in G.pairs(info) do
                if G.type(val)=="number" and G.type(key)=="string" then list[#list+1]=key.."="..G.tostring(val) end
            end
            emit("ram_counters "..G.table.concat(list," "))
        end
    end
    local ok=check_actors() and valid and fast>0 and delegated>0 and b[40]>a[40]
        and k.fallback_count==0 and k.game_managed_allocations and n>0 and t>0 and b[37]>a[37] and b[7]==0 and b[58]==0
        and b[2]>a[2] and b.r3.saved==a.r3.saved and b[52]==0 and b[54]==0 and b[53]==0
    finish(not not (owner and ok), "owner="..G.tostring(not not owner).." activity="..G.tostring(not not ok))
end
inst:DoStaticTaskInTime(1.5,check_actors)
inst:DoStaticTaskInTime(4.3,sample)
