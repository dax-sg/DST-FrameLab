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
