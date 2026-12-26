-- One local screen. No key handlers, gameplay RPCs, global timers or pause
-- requests. Only the active details screen samples the optional Tween API.
local G=GLOBAL
local env=G.getfenv(1)
local api=G.rawget(env,"FrameLabStatusUI")
local add=G.rawget(env,"AddClassPostConstruct")
if not api or G.type(add)~="function" then return end
-- Stock Redux pagination controls. Optional reads must not enter strict.lua.
local scrollback=G.rawget(G,"CONTROL_SCROLLBACK")
local scrollfwd=G.rawget(G,"CONTROL_SCROLLFWD")
local Screen=G.require("widgets/screen")
local Text=G.require("widgets/text")
local TextButton=G.require("widgets/textbutton")
local T=G.require("widgets/redux/templates")
local Image=G.require("widgets/image")
local Widget=G.require("widgets/widget")
local colour={
    ok={.54,.91,.63,1},warn={1,.78,.38,1},bad={1,.51,.45,1},
    gold={.94,.82,.59,1},body={.95,.94,.87,1},muted={.75,.80,.79,1}
}
local function label(root,size,x,y,tint)
    local v=root:AddChild(Text(G.CHATFONT,size,"",tint))
    v:SetClickable(false)
    v:SetPosition(x,y)
    return v
end
local function align(text,value,width,edge,left)
    -- Do not mix a fixed region with Text:SetTruncatedString.
    text:SetTruncatedString(value,width,nil,true)
    local w=text:GetRegionSize()
    local pos=text:GetPosition()
    text:SetPosition(edge+(left and .5 or -.5)*w,pos.y)
end
local function rule(root,y,w)
    local s=root:AddChild(Image("images/global.xml","square.tex"))
    s:SetTint(.95,.82,.58,.35)
    s:SetSize(w,1.6)
    s:SetPosition(0,y)
    s:SetClickable(false)
end
local function button(root,x,callback)
    local b=root:AddChild(T.StandardButton(callback,"",{184,52}))
    b:SetPosition(x,-233)
    b:SetTextSize(24)
    return b
end
local Panel=G.Class(Screen,function(self)
    Screen._ctor(self,"FrameLabStatusScreen")
    self:AddChild(T.BackgroundTint(.66))
    local root=self:AddChild(T.ScreenRoot("FrameLabRoot"))
    local panel=root:AddChild(T.RectangleWindow(1000,566))
    panel:SetScale(1,1)
    panel:SetClickable(false)
    self.heading=label(root,35,0,237,colour.gold)
    self.status=label(root,24,0,196,colour.body)
    self.hint=label(root,21,0,-178,colour.muted)
    rule(root,171,878)
    rule(root,-154,878)
    self.cells={}
    for i=1,9 do
        local y=149-(i-1)*35
        self.cells[i]={label(root,24,0,y,colour.gold),label(root,24,0,y,colour.body)}
    end
    local prev=button(root,-232,function() self:Turn(-1) end)
    local close=button(root,0,function() self:Close() end)
    local nextbtn=button(root,232,function() self:Turn(1) end)
    prev:SetFocusChangeDir(G.MOVE_RIGHT,close)
    close:SetFocusChangeDir(G.MOVE_LEFT,prev)
    close:SetFocusChangeDir(G.MOVE_RIGHT,nextbtn)
    nextbtn:SetFocusChangeDir(G.MOVE_LEFT,close)
    self.default_focus=close
    self.buttons={prev,close,nextbtn}
    self.index=1
    self:Refresh()
end)
local function buttons(self,zh)
    if self.language==zh then return end
    self.language=zh
    self.buttons[1]:SetText(zh and "上一页" or "Previous")
    self.buttons[2]:SetText(zh and "关闭" or "Close")
    self.buttons[3]:SetText(zh and "下一页" or "Next")
end
function Panel:Refresh()
    -- Limit failed samples too. A missing provider must leave Close usable.
    self.elapsed=0
    local ok,d=G.pcall(api.get,true,self.lastSample,self.index)
    local pages=ok and G.type(d)=="table" and d.pages
    local p=G.type(pages)=="table" and pages[self.index]
    if G.type(p)~="table" or G.type(p.title)~="string" or G.type(p.rows)~="table"
        or G.type(d.version)~="string" or G.type(d.context)~="string" or G.type(d.label)~="string" then
        if not self.unavailable then
            G.print("[FrameLabPanel] "..(ok and "Missing status data" or G.tostring(d)))
            self.unavailable=true
        end
        self.lastSample,self.count,self.index=nil,nil,1
        self.heading:SetString("FrameLab")
        self.status:SetColour(colour.warn)
        self.status:SetString("暂无数据 / Status unavailable")
        self.hint:SetString("")
        for _,pair in G.ipairs(self.cells) do
            pair[1]:SetString("")
            pair[2]:SetString("")
        end
        if self.language==nil then self.buttons[2]:SetText("关闭 / Close") end
        return
    end
    self.unavailable=nil
    self.lastSample=d.sample
    self.count=#pages
    self.heading:SetString(G.string.format("%s     %d / %d",p.title,self.index,self.count))
    self.status:SetColour(colour[d.tone] or colour.warn)
    self.status:SetString("FrameLab "..d.version.."     "..d.context.."     "..d.label)
    self.hint:SetTruncatedString(G.type(d.hint)=="string" and d.hint or "",882,nil,true)
    for i,pair in G.ipairs(self.cells) do
        local row=p.rows[i]
        if G.type(row)=="table" and G.type(row.key)=="string" and G.type(row.value)=="string" then
            align(pair[1],row.key,409,-425,true)
            align(pair[2],row.value,430,425,false)
            pair[2]:SetColour(colour[row.tone] or colour.body)
        else
            pair[1]:SetString("")
            pair[2]:SetString("")
        end
    end
    buttons(self,d.chinese==true)
end
function Panel:Turn(n)
    if not self.count or self.count<1 then return end
    self.index=(self.index-1+n)%self.count+1
    self:Refresh()
end
function Panel:OnUpdate(dt)
    self.elapsed=(self.elapsed or 0)+dt
    if self.elapsed>=1 then self:Refresh() end
    return true
end
function Panel:Close()
    local front=G.rawget(G,"TheFrontEnd")
    if front and front:GetActiveScreen()==self then front:PopScreen(self) end
end
function Panel:OnControl(control,down)
    if Screen.OnControl(self,control,down) then return true end
    if not down then
        if control==G.CONTROL_CANCEL or control==G.CONTROL_PAUSE then self:Close() return true end
        if scrollback and control==scrollback then self:Turn(-1) return true end
        if scrollfwd and control==scrollfwd then self:Turn(1) return true end
    end
    return false
end
function Panel:OnDestroy()
    self.lastSample=nil
    Screen.OnDestroy(self)
end
local function open()
    local frontend=G.rawget(G,"TheFrontEnd")
    if not frontend then return false end
    local active=frontend:GetActiveScreen()
    if active and active.name=="FrameLabStatusScreen" then return true end
    if frontend.GetOpenScreenOfType and frontend:GetOpenScreenOfType("FrameLabStatusScreen") then return false end
    api.refresh()
    frontend:PushScreen(Panel())
    return true
end
G.rawset(G,"c_framelab_panel",open)
if not api.show then return end
local function attach(screen,root,pause)
    if not root or screen.framelab_badge then return end
    local b=root:AddChild(TextButton("FrameLabStatus"))
    screen.framelab_badge=b
    b:SetFont(G.CHATFONT)
    b:SetTextSize(22)
    b:SetTextFocusColour({1,1,1,1})
    b:SetOnClick(open)
    local function refresh()
        local ok,d=G.pcall(api.get,false)
        local valid=ok and G.type(d)=="table" and G.type(d.version)=="string" and G.type(d.label)=="string"
        local title=valid and ("FrameLab "..d.version.."  "..d.label) or "FrameLab"
        if b.lastTitle==title then return end
        b.lastTitle=title
        b:SetTextColour(valid and colour[d.tone] or colour.warn)
        b:SetText(title)
        local w=b:GetSize()
        b:SetPosition(G.RESOLUTION_X*.5-32-w*.5,-G.RESOLUTION_Y*.5+(pause and 65 or screen.updatename and 108 or 75))
    end
    -- A widget is owned by this screen and killed with it. No background
    -- sampler survives reload, server join or a closed details screen.
    local elapsed=0
    local timer=b:AddChild(Widget("FrameLabStatusRefresh"))
    timer:SetClickable(false)
    function timer:OnUpdate(dt)
        elapsed=elapsed+dt
        if elapsed>=3 then
            elapsed=0
            local front=G.rawget(G,"TheFrontEnd")
            if front and front:GetActiveScreen()==screen then refresh() end
        end
    end
    api.refresh()
    refresh()
    timer:StartUpdating()
    local anchor=pause and root or screen.submenu or screen.play_button
    if anchor and anchor.focus_flow and not anchor.focus_flow[G.MOVE_RIGHT] then
        if pause then
            -- Applying options replaces PauseScreen.menu. Its parent survives.
            -- Widget tries the focused child first, including other mods' links.
            anchor:SetFocusChangeDir(G.MOVE_RIGHT,function()
                return screen.menu and screen.menu.focus and b or nil
            end)
            b:SetFocusChangeDir(G.MOVE_LEFT,function() return screen.menu end)
        else
            anchor:SetFocusChangeDir(G.MOVE_RIGHT,b)
            b:SetFocusChangeDir(G.MOVE_LEFT,anchor)
        end
    end
end
local function safe(screen,root,pause)
    local ok,err=G.pcall(attach,screen,root,pause)
    if not ok then G.print("[FrameLabPanel] "..G.tostring(err)) end
end
add("screens/redux/mainscreen",function(s) safe(s,s.fixed_root,false) end)
add("screens/redux/multiplayermainscreen",function(s) safe(s,s.fixed_root,false) end)
add("screens/redux/pausescreen",function(s) safe(s,s.proot,true) end)
