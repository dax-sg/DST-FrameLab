-- One local screen. No key handlers, gameplay RPCs, global timers or pause
-- requests. Only the active details screen samples the optional Tween API.
local G=GLOBAL
local env=G.getfenv(1)
local api=G.rawget(env,"FrameLabStatusUI")
local add=G.rawget(env,"AddClassPostConstruct")
if not api or G.type(add)~="function" then return end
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
function Panel:Refresh()
    local ok,d=G.pcall(api.get,true,self.lastSample)
    if not ok or not d then
        self.status:SetString("FrameLab    暂无数据 / Status unavailable")
        self.lastSample=nil
        return
    end
    self.lastSample=d.sample
    self.count=#d.pages
    local p=d.pages[self.index]
    self.heading:SetString(G.string.format("%s     %d / %d",p.title,self.index,self.count))
    self.status:SetColour(colour[d.tone])
    self.status:SetString("FrameLab "..d.version.."     "..d.context.."     "..d.label)
    self.hint:SetTruncatedString(d.hint,882,nil,true)
    for i,pair in G.ipairs(self.cells) do
        local row=p.rows[i]
        if row then
            align(pair[1],row.key,409,-425,true)
            align(pair[2],row.value,430,425,false)
            pair[2]:SetColour(colour[row.tone] or colour.body)
        else
            pair[1]:SetString("")
            pair[2]:SetString("")
        end
    end
    if self.language~=d.chinese then
        self.language=d.chinese
        self.buttons[1]:SetText(d.chinese and "上一页" or "Previous")
        self.buttons[2]:SetText(d.chinese and "关闭" or "Close")
        self.buttons[3]:SetText(d.chinese and "下一页" or "Next")
    end
    self.elapsed=0
end
function Panel:Turn(n)
    if not self.count then return end
    self.index=(self.index-1+n)%self.count+1
    self:Refresh()
end
function Panel:OnUpdate(dt)
    self.elapsed=(self.elapsed or 0)+dt
    if self.elapsed>=1 then self:Refresh() end
    return true
end
function Panel:Close()
    if G.TheFrontEnd:GetActiveScreen()==self then G.TheFrontEnd:PopScreen(self) end
end
function Panel:OnControl(control,down)
    if Screen.OnControl(self,control,down) then return true end
    if not down then
        if control==G.CONTROL_CANCEL or control==G.CONTROL_PAUSE then self:Close() return true end
        if control==G.CONTROL_PAGELEFT then self:Turn(-1) return true end
        if control==G.CONTROL_PAGERIGHT then self:Turn(1) return true end
    end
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
        if not ok or not d then return end
        local title="FrameLab "..d.version.."  "..d.label
        if b.lastTitle==title then return end
        b.lastTitle=title
        b:SetTextColour(colour[d.tone])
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
            if G.TheFrontEnd:GetActiveScreen()==screen then refresh() end
        end
    end
    api.refresh()
    refresh()
    timer:StartUpdating()
    local anchor=pause and screen.menu or screen.submenu or screen.play_button
    if anchor and anchor.focus_flow and not anchor.focus_flow[G.MOVE_RIGHT] then
        anchor:SetFocusChangeDir(G.MOVE_RIGHT,b)
        b:SetFocusChangeDir(G.MOVE_LEFT,anchor)
    end
end
local function safe(screen,root,pause)
    local ok,err=G.pcall(attach,screen,root,pause)
    if not ok then G.print("[FrameLabPanel] "..G.tostring(err)) end
end
add("screens/redux/mainscreen",function(s) safe(s,s.fixed_root,false) end)
add("screens/redux/multiplayermainscreen",function(s) safe(s,s.fixed_root,false) end)
add("screens/redux/pausescreen",function(s) safe(s,s.proot,true) end)
