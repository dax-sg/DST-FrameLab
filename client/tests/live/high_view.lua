-- For a disposable offline profile only. Insert at --TESTCODE in session.lua.
-- Requires a dense scene, controllable camera and the optional OB View test mod.
-- Application-local input only. No Windows input, no user account or save file.
-- The observer belongs to this test and is never included in the mod package.
local cam,fx=G.TheCamera,G.PostProcessor
local function bit(b) return b and 1 or 0 end
local function begin()
    local api=G.getmetatable(fx).__index
    local oldpass=api.EnablePostProcessEffect
    local oldpref=api.SetBloomEnabled
    local paused,resumed,writes=0,0,0
    local function watch(self,id,on,...)
        local result=oldpass(self,id,on,...)
        if self==fx and id==G.PostProcessorEffects.Bloom then
            if on then resumed=resumed+1 else paused=paused+1 end
            log("BLOOM_PASS "..G.tostring(on))
        end
        return result
    end
    local function pref(self,on,...)
        if self==fx then writes=writes+1 end
        return oldpref(self,on,...)
    end
    api.EnablePostProcessEffect=watch
    api.SetBloomEnabled=pref
    local function show(tag)
        local s=G.FrameLabSnapshot()
        local ob=s.bloom or {}
        local cmd=G.rawget(G,"c_framelab_ob")
        local x,_,z=inst.Transform:GetWorldPosition()
        G.print(G.string.format("[FLTEST] HIGH %s %.2f %.2f %.2f %d %d %d %.0f %.0f %d %d %d %d %d %d %d %.1f %.1f %d %d %d %d %d %.0f %.0f",
            tag,x,z,cam.distance,s.mesh_option,s.mesh_requested,s.mesh_status,s.mesh_draws,
            s.mesh_replaced-s.mesh_draws,bit(fx:IsBloomEnabled()),bit(G.Profile:GetBloomEnabled()),
            s.high_view_bloom,bit(cmd),bit(ob.attached),bit(ob.held),ob.threshold or 0,
            ob.wall_hz or 0,ob.anim_draws or 0,ob.changes or 0,paused,resumed,writes,
            bit(G.TheFrontEnd:GetActiveScreen()==inst.HUD),s[52],s[75]))
    end
    local function at(t,fn) inst:DoStaticTaskInTime(t,fn) end
    cam:SetHeadingTarget(270)
    at(3,function()
        show("near")
        G.TheInput:OnRawKey(G.KEY_F9,true)
        G.TheInput:OnRawKey(G.KEY_F9,false)
        log("F9 "..G.tostring(cam.distancetarget))
    end)
    at(4.4,function() show("early") end)
    at(9,function() show("ob") end)
    at(11,function() show("obEnd") cam.distancetarget=132 end)
    at(18,function() show("wide") end)
    at(20,function()
        show("wideEnd")
        cam.distancetarget=30
    end)
    at(26.5,function() show("back") end)
    at(28.5,function()
        show("backEnd")
        if api.EnablePostProcessEffect==watch then api.EnablePostProcessEffect=oldpass end
        if api.SetBloomEnabled==pref then api.SetBloomEnabled=oldpref end
        G.c_framelab()
        report("STABLE")
        status("GAME_DONE")
        at(1.1,function() G.TheSim:Quit() end)
    end)
end
local attempts=0
local function checkTarget()
    local x,_,z=inst.Transform:GetWorldPosition()
    if G.math.abs(x+68)<.8 and G.math.abs(z-204)<.8 and inst.HUD then begin() return end
    attempts=attempts+1
    if attempts>120 then log("no target") G.TheSim:Quit() return end
    inst:DoStaticTaskInTime(.4,checkTarget)
end
checkTarget()
