local seen,visits={},0
local function finish(inst,ok)
    log(ok and "PASS trip" or "FAILED trip")
    inst:DoStaticTaskInTime(.3,function() G.TheSim:Quit() end)
end
local function record(inst,ok,before,sample)
    local w=G.TheWorld
    local dest=w:HasTag("cave") and "cave" or "forest"
    local x=G.FrameLabSnapshot()
    local j=G.DSTFastJump.Diagnostics()
    local t=G.DST_ANIMATION_TWEEN.GetStats()
    local a=G.FrameLabSaveStatus()
    local k=x.compatibility
    local diff=t.interpolated_frames-before.interpolated_frames
    local n=t.tweened_elements-before.tweened_elements
    local z=G.FrameLabTweenSample(sample)
    local guard=k.wildrender_dll and k.render_deferred and k.render_owner=="wildrender" and x.r3.status==-2 and not x.r3.ready
    if z.joint_active then log(G.string.format("JOINT saved=%d batches=%d frames=%d elements=%d",z.saved-sample.saved,z.batches-sample.batches,z.interpolated_frames-sample.interpolated_frames,z.tweened_elements-sample.tweened_elements)) end
    local r3=x.r3.ready and x.r3.status==3 and z.joint_active
    local assets=G.Settings.current_world_asset==dest and G.Settings.last_world_asset==dest
    local active=k.native and k.native_build==11200 and x[58]==0 and x[7]==0 and k.game_build==768736
    log(G.string.format("VISIT n=%d dest=%s assets=%s prev=%s success=%d fallbacks=%d phase=%s last=%s reads=%d jump=%d map=%s physics=%d skip=%d tween=%d elements=%d owner=%s r3=%d joint=%s ready=%s",visits,dest,G.tostring(G.Settings.current_world_asset),G.tostring(G.Settings.last_world_asset),j.successful,j.fallbacks,j.phase,j.last,a.reads,a.jump_reads,j.map_result,x[58],x[7],diff,n,k.render_owner,x.r3.status,G.tostring(z.joint_active),G.tostring(x.r3.ready)))
    local h=G.FrameLabHealth(true)
    if h.pages[5] then
        local parts={}
        for _,row in G.ipairs(h.pages[5].rows) do parts[#parts+1]=row.value end
        log("RAM_UI "..G.table.concat(parts," | "))
        local feat={}
        for _,row in G.ipairs(h.pages[2].rows) do feat[#feat+1]=row.value end
        log("FEATURE_UI "..G.table.concat(feat," | "))
    end
    local count=0
    local names={}
    for _,id in G.ipairs(G.ModManager:GetEnabledModNames()) do
        if id:match("^flqa") then
            local env=G.ModManager:GetMod(id)
            if env and env.modinfo and not env.modinfo.failed then count=count+1 names[#names+1]=id:sub(5) end
        end
    end
    log(G.string.format("CHECK installed=%d mods=%s native=%s host=%s status=%s owner=%s cave=%s forest=%s lang=%s physics=%s skipped=%s",count,G.table.concat(names,","),G.tostring(h.native),G.tostring(h.provider),h.status,k.render_owner,G.tostring(j.cave_success),G.tostring(j.forest_success),G.tostring(h.chinese),G.tostring(k.physics_mode),G.tostring(k.skipped_steps)))
    if visits==1 then
       local result,worked=G.pcall(paneltest,nil)
       log("PANEL_WORLD "..G.tostring(result).." "..G.tostring(worked))
    end
    ok=ok and h.native and h.skipped==0 and #h.pages==6 and (j.cave_success==(visits>=2 and 1 or 0)) and j.forest_success==(visits==3 and 1 or 0)
    if not (ok and active and assets and EXPECT_RENDER and diff>0 and n>0 and j.successful==visits-1 and j.fallbacks==0 and j.phase=="idle" and dest==(visits==2 and "cave" or "forest")) then
        return finish(inst,false)
    end
    if visits>=VISITS then finish(inst,true) else log("READY "..dest) end
end
AddPlayerPostInit(function(inst)
    if G.TheWorld.ismastersim then return end
    local tries=0
    local function start()
        if not inst:IsValid() or seen[inst] then return end
        tries=tries+1
        if inst~=G.ThePlayer or not inst.HUD then
            if tries<48 then inst:DoStaticTaskInTime(.2,start) end
            return
        end
        seen[inst]=true
        visits=visits+1
        log("HUD "..G.tostring(visits))
        if not (G.rawget(G,"FrameLabSnapshot") and G.rawget(G,"DSTFastJump") and G.rawget(G,"DST_ANIMATION_TWEEN")) then return finish(inst,false) end
        local before=G.DST_ANIMATION_TWEEN.GetStats()
        local sample=G.FrameLabTweenSample()
        if FIRST_PROBE and visits==1 then
            probe(G,inst,function(ok)record(inst,ok,before,sample)end)
        else
            inst:DoStaticTaskInTime(.85,function()record(inst,true,before,sample)end)
        end
    end
    inst:DoStaticTaskInTime(.75,start)
end)

