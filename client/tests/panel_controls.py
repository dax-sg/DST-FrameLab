"""Read-only LuaJIT test of FrameLab's complete panel and DST input dispatch.

Usage: python -B panel_controls.py --game "DST folder" --lua "luajit.exe"
No client is started. Rendering, sound, timers and the health source are stubs.
"""
import argparse
import re
import subprocess
import zipfile
from pathlib import Path

TESTS = Path(__file__).resolve().parent
PANEL = TESTS.parent / "localmod" / "FrameLabClient" / "framelab_panel.lua"


def methods(source, *names):
    """Use stock top-level Lua functions verbatim, independent of line numbers."""
    parts = []
    for name in names:
        match = re.search(r"^function " + re.escape(name) + r"\(.*?^end\b", source, re.M | re.S)
        if not match:
            raise RuntimeError("missing game method " + name)
        parts.append(match[0])
    return "\n".join(parts)


def quote(code):
    if "]====]" in code:
        raise ValueError("unexpected Lua delimiter")
    return "[====[" + code + "]====]"


def build(game, panel):
    with zipfile.ZipFile(game / "data/databundles/scripts.zip") as scripts:
        def load(name):
            return scripts.read("scripts/" + name + ".lua").decode("utf-8-sig")

        constants = "\n".join(line for line in load("constants").splitlines()
                              if re.match(r"^(CONTROL_\w+|MOVE_\w+|RESOLUTION_[XY])\s*=", line))
        source = [
            "IsConsole=function() return false end",
            load("strict"), load("class"), constants,
            methods(load("util"), "FunctionOrValue"),
            WIDGET,
            methods(load("widgets/widget"), "Widget:OnControl", "Widget:OnFocusMove",
                    "Widget:SetFocus", "Widget:SetFocusFromChild", "Widget:ClearFocus",
                    "Widget:IsVisible", "Widget:SetFocusChangeDir", "Widget:GetDeepestFocus"),
            BUTTON,
            methods(load("widgets/button"), "Button:OnControl", "Button:ResetPreClickPosition",
                    "Button:OnLoseFocus"),
            methods(load("widgets/screen"), "Screen:SetDefaultFocus", "Screen:OnDestroy"),
            methods(load("frontend"), "FrontEnd:OnControl", "FrontEnd:OnFocusMove",
                    "FrontEnd:GetActiveScreen", "FrontEnd:GetOpenScreenOfType"),
            FRONTEND,
            "local panelcode=" + quote(panel),
            (TESTS / "live/panel120.lua").read_text("utf-8-sig"),
            TEST,
        ]
        return "\n".join(source).encode("utf-8")


WIDGET = r"""
local G=_G
local function noop() end
function toarrayornil(...) if select("#",...)>0 then return {...} end end
function ipairs_reverse(t)
    return function(_,k) if k>1 then return k-1,t[k-1] end end,nil,#t+1
end
local Widget=Class(function(self,name)
    self.name,self.children,self.focus_flow,self.focus_flow_args=name,{},{},{}
    self.focus,self.shown,self.enabled=false,true,true
end)
function Widget:AddChild(child)
    self.children[child]=child
    child.parent=self
    return child
end
function Widget:Kill()
    for child in pairs(self.children) do child:Kill() end
    if self.parent then self.parent.children[self]=nil end
    self.dead=true
end
function Widget:StartUpdating() self.updating=true end
function Widget:StopUpdating() self.updating=false end
function Widget:SetString(value) assert(type(value)=="string") self.value=value end
function Widget:GetString() return self.value or "" end
function Widget:GetRegionSize() return #self:GetString()+1,24 end
function Widget:SetColour(t) assert(type(t)=="table") end
function Widget:GetPosition() return {y=1} end
function Widget:GetLocalPosition() return 0 end
Widget.SetTruncatedString=Widget.SetString
Widget.SetScale,Widget.SetSize,Widget.SetPosition,Widget.SetTint=noop,noop,noop,noop
Widget.SetClickable,Widget.OnLoseFocus=noop,noop
"""

BUTTON = r"""
local Button=Class(Widget,function(self,name)
    Widget._ctor(self,name)
    self.control,self.stopclicksound,self.clickoffset=CONTROL_ACCEPT,true,0
    self.text=self:AddChild(Widget("text"))
    self.textcolour={}
end)
function Button:IsEnabled() return self.enabled end
function Button:IsDisabledState() return not self.enabled end
function Button:IsSelected() return false end
function Button:SetText(s) self.text:SetString(s) end
function Button:GetSize() return self.text:GetRegionSize() end
function Button:SetOnClick(fn) self.onclick=fn end
Button.SetTextSize,Button.SetFont,Button.SetTextFocusColour=noop,noop,noop
Button.SetTextColour=Widget.SetColour
local Screen=Class(Widget,function(self,name)
    Widget._ctor(self,name)
    self.is_screen=true
end)
local FrontEnd={screenstack={}}
"""

FRONTEND = r"""
TheSim={FeedbackEnabled=function() return false end}
TheFrontEnd=FrontEnd
ThePlayer=false
CHATFONT="mock"
CONSOLE_ENABLED,DEBUG_MENU_ENABLED,SHOWLOG_ENABLED,DEBUGRENDER_ENABLED=false,false,false,false
function FrontEnd:GetSound() return {PlaySound=noop} end
function FrontEnd:IsControlsDisabled() return false end
function FrontEnd:PushScreen(s)
    table.insert(self.screenstack,s)
    s:SetDefaultFocus()
end
function FrontEnd:PopScreen(s)
    assert(s==table.remove(self.screenstack))
    s:OnDestroy()
end
local templates={BackgroundTint=Widget,ScreenRoot=Widget,RectangleWindow=Widget}
function templates.StandardButton(fn,s)
    local b=Button("button")
    b:SetOnClick(fn)
    b:SetText(s)
    return b
end
local modules={
    ["widgets/screen"]=Screen, ["widgets/text"]=Widget, ["widgets/textbutton"]=Button,
    ["widgets/redux/templates"]=templates, ["widgets/image"]=Widget, ["widgets/widget"]=Widget
}
function require(name) return assert(modules[name],name) end
local function log(s) print(s) end
local pages={}
for i=1,7 do pages[i]={title="Test "..i,rows={{key="row",value="value"}}} end
local mode,calls,zh="ok",0,false
function FrameLabHealth()
    calls=calls+1
    if mode=="error" then error("test: sample failed") end
    if mode=="empty" then return {pages={}} end
    if mode=="missing" then return nil end
    return {version="test",context="menu",label="running",status="ok",tone="ok",
            chinese=zh,pages=pages,hint="test"}
end
local function badge(screen) return assert(screen.framelab_badge) end
"""

TEST = r"""
local function install()
    local hooks={}
    local env={GLOBAL=G, FrameLabStatusUI={get=FrameLabHealth,refresh=noop,show=true},
       AddClassPostConstruct=function(name,fn) hooks[name]=fn end}
    setfenv(assert(loadstring(panelcode,"@framelab_panel.lua")),env)()
    return hooks
end
local function mount(hooks,name,anchor)
    local s=Screen(name)
    local root=s:AddChild(Widget("root"))
    s.fixed_root,s.proot=root,root
    s[anchor]=root:AddChild(Widget("anchor"))
    local attach=assert(hooks["screens/redux/"..name])
    attach(s)
    local b=badge(s)
    attach(s)
    assert(badge(s)==b)
    FrontEnd:PushScreen(s)
    return s,b
end
local function press(button,ctrl)
    button:SetFocus()
    assert(FrontEnd:OnControl(ctrl,true))
    assert(FrontEnd:OnControl(ctrl,false))
end
local hooks=install()
local main=mount(hooks,"mainscreen","play_button")
assert(paneltest(main))
assert(c_framelab_panel())
local p=FrontEnd:GetActiveScreen()
assert(c_framelab_panel() and #FrontEnd.screenstack==2)
local popup=Screen("modal")
FrontEnd:PushScreen(popup)
assert(not c_framelab_panel() and #FrontEnd.screenstack==3)
p:Close()
assert(FrontEnd:GetActiveScreen()==popup)
FrontEnd:PopScreen(popup)
-- No focused child: every unhandled release used to read CONTROL_PAGELEFT.
p:SetFocus()
for i=0,CONTROL_CUSTOM_START do
    local before=p.index
    if i~=CONTROL_CANCEL and i~=CONTROL_PAUSE then
        assert(not FrontEnd:OnControl(i,true) and p.index==before)
        local used=FrontEnd:OnControl(i,false)
        if i==CONTROL_SCROLLBACK then assert(used and p.index==7)
        elseif i==CONTROL_SCROLLFWD then assert(used and p.index==1)
        else assert(not used and p.index==before) end
    end
end
-- Stock Button must cancel a click if focus leaves before release.
p.buttons[3]:SetFocus()
assert(FrontEnd:OnControl(CONTROL_PRIMARY,true))
p:SetFocus()
assert(not FrontEnd:OnControl(CONTROL_PRIMARY,false) and p.index==1)
-- A child consuming scroll takes precedence over local pagination.
local child=p.buttons[3]
child:SetFocus()
child.OnControl=function(_,control) return control==CONTROL_SCROLLFWD end
assert(FrontEnd:OnControl(CONTROL_SCROLLFWD,false) and p.index==1)
child.OnControl=nil
assert(not FrontEnd:OnControl(CONTROL_PAUSE,true))
assert(FrontEnd:OnControl(CONTROL_PAUSE,false) and p.dead)
FrontEnd:PopScreen(main)

local multi=mount(hooks,"multiplayermainscreen","submenu")
zh=true
assert(paneltest(multi))
FrontEnd:PopScreen(multi)
local pause,b=mount(hooks,"pausescreen","menu")
assert(paneltest(pause))
for i=1,3 do
    pause.menu:SetFocus()
    assert(FrontEnd:OnFocusMove(MOVE_RIGHT,true) and b.focus)
    assert(FrontEnd:OnFocusMove(MOVE_LEFT,true) and pause.menu.focus)
    pause.menu:Kill()
    pause.menu=pause.proot:AddChild(Widget("replacement"))
end
pause.menu:SetFocus()
local foreign=pause.proot:AddChild(Widget("another mod"))
pause.menu:SetFocusChangeDir(MOVE_RIGHT,foreign)
assert(FrontEnd:OnFocusMove(MOVE_RIGHT,true) and foreign.focus)
assert(not FrontEnd:OnFocusMove(MOVE_RIGHT,true))
FrontEnd:PopScreen(pause)

mode="error"
local empty,entry=mount(hooks,"mainscreen","play_button")
assert(#entry.text:GetString()>0)
for _,state in ipairs({"error","empty","missing"}) do
    mode=state
    press(entry,CONTROL_PRIMARY)
    p=FrontEnd:GetActiveScreen()
    assert(p.name=="FrameLabStatusScreen" and not p.count and #p.buttons[2].text:GetString()>0)
    p:Turn(1)
    local n=calls
    p:OnUpdate(.5)
    assert(calls==n)
    p:OnUpdate(.55)
    assert(calls==n+1)
    press(p.buttons[2],CONTROL_PRIMARY)
    assert(p.dead and FrontEnd:GetActiveScreen()==empty)
end
assert(c_framelab_panel())
p=FrontEnd:GetActiveScreen()
mode="ok"
p:OnUpdate(1.05)
assert(p.count==7 and p.index==1 and p.buttons[2].text:GetString()=="关闭")
p:Turn(-1)
mode="empty"
p:OnUpdate(1.05)
assert(not p.count and p.index==1 and p.cells[1][1]:GetString()=="")
assert(FrontEnd:OnControl(CONTROL_CANCEL,false) and p.dead)
FrontEnd:PopScreen(empty)

-- Missing optional controls must not enter strict.lua or hijack other input.
local left,right=CONTROL_SCROLLBACK,CONTROL_SCROLLFWD
CONTROL_SCROLLBACK,CONTROL_SCROLLFWD=nil,nil
local mt=getmetatable(G)
mt.__declared.CONTROL_SCROLLBACK,mt.__declared.CONTROL_SCROLLFWD=nil,nil
mode="ok"
install()
assert(c_framelab_panel())
p=FrontEnd:GetActiveScreen()
assert(not FrontEnd:OnControl(left,false) and not FrontEnd:OnControl(right,false) and p.index==1)
press(p.buttons[3],CONTROL_PRIMARY)
assert(p.index==2)
press(p.buttons[2],CONTROL_ACCEPT)
assert(#FrontEnd.screenstack==0)
print("PASS controls 0.."..CONTROL_CUSTOM_START..", 7 pages, focus, close, recovery and optional controls")
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", required=True, type=Path)
    parser.add_argument("--lua", required=True, type=Path)
    args = parser.parse_args()
    panel = PANEL.read_text("utf-8-sig")
    probe = (TESTS / "live/panel120.lua").read_text("utf-8-sig")
    if probe not in (TESTS / "live/v8_ab.lua").read_text("utf-8-sig"):
        raise SystemExit("live panel probes have diverged")
    chunk = build(args.game, panel)
    for flags in ([], ["-joff"]):
        result = subprocess.run([str(args.lua), *flags, "-"], input=chunk, timeout=10,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        print("LuaJIT", flags or ["default"], result.stdout.decode("utf-8", "replace").strip())
        if result.returncode or b"PASS controls" not in result.stdout:
            raise SystemExit("panel input regression failed")


if __name__ == "__main__":
    main()
