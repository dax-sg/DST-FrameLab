local function paneltest(screen)
    local b=screen and screen.framelab_badge
    local label=b and b.text:GetString() or "console"
    local g=G.rawget(G,"FrameLabHealth")
    if not g then log("NO_HEALTH") return false end
    local h=g(true)
    log(G.string.format("HEALTH lang=%s stage=%s source=%s host=%s dll=%s status=%s mask=%s badge=%s",
        G.tostring(h.chinese),G.tostring(h.code),G.tostring(h.folder),G.tostring(h.provider),G.tostring(h.build),h.status,G.tostring(h.mask),label))
    local cmd=G.rawget(G,"c_framelab_panel")
    if not cmd then log("NO_PANEL") return false end
    if b then b.onclick() else cmd() end
    local p=G.TheFrontEnd:GetActiveScreen()
    if p.name~="FrameLabStatusScreen" then log("NO_SCREEN") return false end
    local ok,err=G.pcall(function()
        G.assert(p.count==6 and p.index==1)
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
            p.buttons[3].onclick()
        end
        G.assert(p.index==1)
        p.buttons[1].onclick()
        G.assert(p.index==6)
        p:OnUpdate(1.1)
        log("PANEL pages=6 width="..G.tostring(widest).." close="..G.tostring(p.buttons[2].text:GetString()).." badge="..G.tostring(b~=nil))
    end)
    p:OnControl(G.CONTROL_CANCEL,false)
    if not ok then log("PANEL_FAIL "..G.tostring(err)) end
    return ok and G.TheFrontEnd:GetActiveScreen()~=p
end

