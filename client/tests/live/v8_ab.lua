-- Isolated QA only, independent of both FrameLab packages.
local G=GLOBAL
local port=PORT8
local wild=WILD8
local fmt,raw=G.string.format,G.rawget
local function log(text) print("[FL8] "..text) end
local function quit(ok,why)
    log((ok and "PASS " or "FAIL ")..why)
    local inst=G.ThePlayer or (G.TheFrontEnd and G.TheFrontEnd:GetActiveScreen() and G.TheFrontEnd:GetActiveScreen().inst)
    if inst then inst:DoStaticTaskInTime(.4,function() G.TheSim:Quit() end)
    else G.TheSim:Quit() end
end
local function paneltest(screen)
    local front=G.TheFrontEnd
    local b=screen and screen.framelab_badge
    local label=b and b.text:GetString() or "console"
    local g=G.rawget(G,"FrameLabHealth")
    if not g then log("NO_HEALTH") return false end
    local h=g(true)
    log(G.string.format("HEALTH lang=%s stage=%s source=%s host=%s dll=%s status=%s mask=%s badge=%s",
        G.tostring(h.chinese),G.tostring(h.code),G.tostring(h.folder),G.tostring(h.provider),G.tostring(h.build),h.status,G.tostring(h.mask),label))
    for _,row in G.ipairs(h.pages[2].rows) do log("FEATURE "..row.key.." = "..row.value) end
    local cmd=G.rawget(G,"c_framelab_panel")
    if not cmd then log("NO_PANEL") return false end
    -- Route synthetic controls only to the isolated screen under test.
    -- Calling onclick() directly skips the FrontEnd/Screen/Widget dispatch.
    local function press(owner,button,ctrl)
        G.assert(front:GetActiveScreen()==owner and not front:IsControlsDisabled(),"inactive panel test target")
        button:SetFocus()
        G.assert(button.focus and front:OnControl(ctrl,true),"button press")
        G.assert(front:OnControl(ctrl,false),"button release")
    end
    if front:GetActiveScreen()~=screen or front:IsControlsDisabled() then
        local top=front:GetActiveScreen()
        log("INACTIVE_SCREEN "..G.tostring(top and top.name).." blocked="..G.tostring(front:IsControlsDisabled()))
        return false
    end
    G.assert(b,"FrameLab badge missing")
    press(screen,b,G.CONTROL_PRIMARY)
    local p=front:GetActiveScreen()
    if not p or p.name~="FrameLabStatusScreen" then log("NO_SCREEN") return false end
    local ok,err=G.pcall(function()
        G.assert(p.count==#h.pages and p.count==7 and p.index==1)
        local widest=0
        for i=1,p.count do
            local page=h.pages[i]
            G.assert(p.index==i and p.heading:GetString():find(page.title,1,true))
            for k,item in G.ipairs(page.rows) do
                local row=p.cells[k]
                local w1=row[1]:GetRegionSize()
                local w2=row[2]:GetRegionSize()
                widest=G.math.max(widest,w1+w2)
                G.assert(w1+w2<850 and w1>0 and w2>0)
                G.assert(row[1]:GetString()==item.key)
            end
            press(p,p.buttons[3],G.CONTROL_PRIMARY)
            -- An unrelated key release on page two used to trigger strict.lua.
            G.assert(not front:OnControl(G.CONTROL_SECONDARY,false))
        end
        G.assert(p.index==1)
        p:SetFocus()
        G.assert(not front:OnControl(G.CONTROL_PRIMARY,false) and p.index==1)
        p.buttons[2]:SetFocus()
        G.assert(front:OnFocusMove(G.MOVE_LEFT,true) and p.buttons[1].focus)
        press(p,p.buttons[1],G.CONTROL_ACCEPT)
        G.assert(p.index==p.count)
        front:OnControl(G.CONTROL_SCROLLFWD,true)
        G.assert(p.index==p.count and front:OnControl(G.CONTROL_SCROLLFWD,false) and p.index==1)
        front:OnControl(G.CONTROL_SCROLLBACK,true)
        G.assert(p.index==1 and front:OnControl(G.CONTROL_SCROLLBACK,false) and p.index==p.count)
        p:OnUpdate(1.1)
        log("PANEL pages="..G.tostring(p.count).." width="..G.tostring(widest).." close="..G.tostring(p.buttons[2].text:GetString()).." badge="..G.tostring(b~=nil).." controls=passed")
        G.assert(front:OnControl(G.CONTROL_CANCEL,false) and front:GetActiveScreen()==screen)
        press(screen,b,G.CONTROL_PRIMARY)
        local p2=front:GetActiveScreen()
        G.assert(p2~=p and p2.name=="FrameLabStatusScreen" and p2.index==1 and p2.count==7)
        press(p2,p2.buttons[2],G.CONTROL_PRIMARY)
        G.assert(front:GetActiveScreen()==screen)
        log("REOPEN "..G.tostring(screen.name).." close=passed")
    end)
    if not ok then
        log("PANEL_FAIL "..G.tostring(err))
        if front:GetActiveScreen()==p then p:Close() end
    end
    return ok and front:GetActiveScreen()==screen
end

AddClassPostConstruct("screens/redux/mainscreen",function(screen)
    screen.auto_login_started=true
    if screen.inst._AutoLoginTask then screen.inst._AutoLoginTask:Cancel() screen.inst._AutoLoginTask=nil end
    if raw(G,"FL8_started") then return end
    G.rawset(G,"FL8_started",true)
    local snap=raw(G,"FrameLabSnapshot")
    if not snap then return quit(false,"no native client") end
    local s=snap()
    log(fmt("MENU ms=%.3f build=%d game=%d r3=%s load=%s",s[1],s.compatibility.native_build,s.compatibility.game_build,G.tostring(s.r3.selected),s.loading))
    screen.inst:DoStaticTaskInTime(1.3,function()
        if not s.r3.selected or not s.loading:find("jump=1",1,true) then return quit(false,"configuration") end
        log("MENU_TWEEN "..G.tostring(raw(G,"DST_ANIMATION_TWEEN")~=nil))
        local ok,valid=G.pcall(paneltest,screen)
        log("PANEL "..G.tostring(ok).." "..G.tostring(valid))
        if not ok or not valid then return quit(false,"panel input") end
        G.TheNet:NotifyAuthenticationFailure()
        G.TheFrontEnd:SetOfflineMode(true)
        if G.Profile then G.Profile.ShouldWarnModsEnabled=function() return false end end
        log(fmt("JOIN ms=%.3f",snap()[1]))
        if not G.c_connect("127.0.0.1",port) then return quit(false,"connect") end
    end)
end)
AddClassPostConstruct("screens/redux/lobbyscreen",function(screen)
    if raw(G,"FL8_spawn") then return end
    G.rawset(G,"FL8_spawn",true)
    log("LOBBY")
    screen.inst:DoStaticTaskInTime(.3,function()
        G.TheFrontEnd:Fade(G.FADE_OUT,.3,function()
            G.TheFrontEnd:PopScreen()
            G.TheNet:SendSpawnRequestToServer("wilson","wilson_none","","","","",{},nil)
        end,nil,nil,"white")
    end)
end)
local function pausetest(inst,n)
    local front=G.TheFrontEnd
    local active=front:GetActiveScreen()
    G.assert(active==inst.HUD and not front:IsControlsDisabled(),"HUD not active")
    G.assert(front:OnControl(G.CONTROL_PAUSE,false),"open pause")
    local pause=front:GetActiveScreen()
    G.assert(pause.name=="PauseScreen" and pause.framelab_badge,"pause badge missing")
    local old=pause.menu
    pause:BuildMenu()
    G.assert(pause.menu and pause.menu~=old,"pause menu not rebuilt")
    G.assert(paneltest(pause),"pause panel")
    G.assert(front:OnControl(G.CONTROL_PAUSE,false) and front:GetActiveScreen()==active,"resume")
    log("PAUSE n="..G.tostring(n).." rebuilt=passed controls=passed")
end
local seen,visits={},0
local function meter(inst,n)
    if not raw(G,"DSTFastJump") or not raw(G,"DST_ANIMATION_TWEEN") then return quit(false,"world APIs") end
    local x=G.FrameLabSnapshot()
    local ref=G.FrameLabTweenSample()
    local t=G.DST_ANIMATION_TWEEN.GetStats()
    log(fmt("BEGIN %d ms=%.3f frames=%d",n,x[1],x.r3.frames))
    inst:DoStaticTaskInTime(3,function()
        local y=G.FrameLabSnapshot()
        local z=G.FrameLabTweenSample(ref)
        local a=G.DST_ANIMATION_TWEEN.GetStats()
        local j=G.DSTFastJump.Diagnostics()
        local d=G.FrameLabSaveStatus()
        local k=y.compatibility
        local h=G.FrameLabHealth(true)
        local dst=G.TheWorld:HasTag("cave") and "cave" or "forest"
        local m=raw(G,"FrameLabModules") and G.FrameLabModules()
        local delta=y.r3.frames-x.r3.frames
        local frames=a.interpolated_frames-t.interpolated_frames
        local elems=a.tweened_elements-t.tweened_elements
        local actual=wild and k.wildrender_dll and k.render_deferred and k.render_owner=="wildrender" and y.r3.status==-2 and not y.r3.ready
            or not wild and y.r3.status==3 and y.r3.ready and z.joint_active and delta>0
        local ready=k.native and k.game_build==768999 and k.revision==81704 and k.disabled_mask==0 and y[58]==0 and y[7]==0 and h.native and h.skipped==0 and #h.pages==7
            and G.Settings.current_world_asset==dst and G.Settings.last_world_asset==dst and dst==(n==2 and "cave" or "forest")
            and j.successful==n-1 and j.fallbacks==0 and j.phase=="idle" and frames>0 and elems>0 and actual
        log(fmt("SAMPLE n=%d dest=%s ms=%.3f duration=%.3f frames=%d fps=%.3f build=%d sites=%d disabled=%d physics=%d skip=%d owner=%s r3=%d joint=%s tween=%d elements=%d saved=%d success=%d fallback=%d phase=%s reads=%d jump=%d health=%s host=%s ready=%s",
            n,dst,y[1],y[1]-x[1],delta,delta*1000/(y[1]-x[1]),k.native_build,y[15],k.disabled_mask,y[58],y[7],k.render_owner,y.r3.status,G.tostring(z.joint_active),frames,elems,y.r3.saved-x.r3.saved,j.successful,j.fallbacks,j.phase,d.reads,d.jump_reads,h.status,G.tostring(h.provider),G.tostring(ready)))
        if m then
            log(fmt("MODULES n=%d native=%d loading=%d sites=%d pages=%d rounds=%d render=%d transfer=%d bind=%d",
                n,#m.native,#m.loading,m.sites,m.pages,m.rounds,m.native[12].state,m.loading[3].state,m.loading[5].state))
            if n==1 then G.c_framelab_modules() end
            ready=ready and m.ready and m.sites==y[15] and m.pages<=m.sites and #m.native==13 and #m.loading==6
        end
        if not ready then return quit(false,"sample") end
        local stats=G.FrameLabLoadingDiagnostics()
        log(fmt("PATH n=%d revision=%d flags=%d saves=%s join=%s assets=%s jump=%s bloom=%s hits=%s zip=%s anim=%s direct=%s",
            n,k.revision,k.feature_mask,G.tostring(h.saves),G.tostring(h.join),G.tostring(h.assets_requested),G.tostring(h.jump),
            G.tostring(y.high_view_bloom),G.tostring(stats.source_hits),G.tostring(stats.zip_hits),G.tostring(stats.anim_stream_hits),G.tostring(y[40])))
        if not (h.join and h.assets_requested and h.jump and not h.public_only and h.saves=="ready" and h.status=="ok") then
            return quit(false,"status")
        end
        local ok,reason=G.pcall(pausetest,inst,n)
        if not ok then return quit(false,"pause "..G.tostring(reason)) end
        log("END "..n)
        if n==3 or wild then quit(true,"trip") end
    end)
end
AddPlayerPostInit(function(inst)
    if G.TheWorld.ismastersim then return end
    local tries=0
    local function start()
        if not inst:IsValid() or seen[inst] then return end
        tries=tries+1
        if inst~=G.ThePlayer or not inst.HUD then
            if tries<180 then inst:DoStaticTaskInTime(G.FRAMES,start) end
            return
        end
        seen[inst]=true
        visits=visits+1
        local n=visits
        local x=G.FrameLabSnapshot()
        log(fmt("HUD %d ms=%.3f",n,x[1]))
        inst:DoStaticTaskInTime(.9,function() meter(inst,n) end)
    end
    inst:DoStaticTaskInTime(0,start)
end)
