-- Integration fixture for a fresh offline profile, based on fesily's test harness.
local G=GLOBAL
local port=0 -- substituted by tests/client.py
local passage=false -- isolated cross-shard test only
local function log(msg) print("[FLTEST] "..msg) end
local function status(event)
    local snap=G.rawget(G,"FrameLabSnapshot")
    if not snap then log(event.." no_plugin tick="..G.tostring(G.TheSim:GetTick())) return end
    local s=snap()
    log(G.string.format("%s abi=%d runtime=%d features=%d client=%d sites=%d jit=%s tick=%d phys=%d direct=%.0f zip=%.0f calls=%.0f migrated=%d other=%d uniforms=%.0f trim=%.0f draws=%.0f culled=%.0f packets=%.0f",event,s[36],s[48],s[14],s[16],s[15],G.tostring(s.jit),s.tick,s[2],s[40],s[41],s[38],s[50],s[51],s[52],s[53],s[54],s[55],s[56]))
end
log("fixture started")
AddClassPostConstruct("screens/redux/mainscreen",function(screen)
    screen.auto_login_started=true
    if screen.inst._AutoLoginTask then screen.inst._AutoLoginTask:Cancel() screen.inst._AutoLoginTask=nil end
    if G.rawget(G,"FL_started") then return end
    G.rawset(G,"FL_started",true)
    log("MENU")
    screen.inst:DoStaticTaskInTime(2.0,function()
        status("MENU_READY")
        if port==0 then
            log("MENU_DONE")
            G.TheSim:Quit()
            return
        end
        G.TheNet:NotifyAuthenticationFailure()
        G.TheFrontEnd:SetOfflineMode(true)
        if G.Profile then G.Profile.ShouldWarnModsEnabled=function() return false end end
        log("offline loopback")
        if not G.c_connect("127.0.0.1",port) then log("connection failed") end
    end)
end)
AddClassPostConstruct("screens/redux/lobbyscreen",function(screen)
    if G.rawget(G,"FL_spawn") then return end
    G.rawset(G,"FL_spawn",true)
    log("LOBBY")
    screen.inst:DoStaticTaskInTime(1,function()
        G.TheFrontEnd:Fade(G.FADE_OUT,1,function()
            G.TheFrontEnd:PopScreen()
            G.TheNet:SendSpawnRequestToServer("wilson","wilson_none","","","","",{},nil)
        end,nil,nil,"white")
    end)
end)
AddPlayerPostInit(function(inst)
    if G.TheWorld.ismastersim then return end
    inst:DoStaticTaskInTime(2,function()
        if inst~=G.ThePlayer then return end
        status("PLAYING")
        local function report(label)
            if inst==G.ThePlayer and inst:IsValid() and inst.HUD then
                local x,y,z=inst.Transform:GetWorldPosition()
                local q=G.TheSim:FindEntities(x,y,z,30)
                log(G.string.format("%s localplayer=1 hud=1 near=%d awake=%s", label,#q,G.tostring(not inst:IsAsleep())))
            else log(label.." lost player") end
        end
        report("PLAYER")
        --TESTCODE
    end)
end)
