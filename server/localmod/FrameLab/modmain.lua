-- Native entry is owned by DontStarveLuaJIT2. Standard DST loads this mod normally.
local G = GLOBAL
-- Only loose mods have a physical directory at this stage. Workshop
-- prewarm runs in plugin_main, before importing framelab_runtime.lua.
local function prewarm()
    if G.rawget(G,"WORLDGEN_MAIN")~=nil then return end
    local sj=G.rawget(G,"starvejit")
    if G.rawget(G,"FrameLabSnapshot") or G.rawget(G,"c_framelab") or
       (G.type(sj)=="table" and G.rawget(sj,"version")~=nil) then return end
    local load,jump=G.rawget(G,"DSTFastLoading"),G.rawget(G,"DSTFastJump")
    local function external(api)
        return G.type(api)=="table" and G.type(G.rawget(api,"Status"))=="function"
            and G.rawget(api,"FrameLabOwner")~="framelab.windows.v6"
    end
    if external(load) or external(jump) then return end
    local owner=G.getfenv(1)
    local get=G.rawget(owner,"GetModConfigData")
    local folder=G.rawget(owner,"modname")
    local pkg=G.rawget(G,"package")
    local data=G.rawget(G,"CWD")
    if G.type(get)~="function" or G.type(folder)~="string" or
        not folder:match("^[%w_%-]+$") or folder:lower():match("^workshop%-") or
        G.type(data)~="string" or not pkg or G.type(pkg.loadlib)~="function" then return end
    local client=false
    if get("FastJoin",client)~=1 then return end
    local workers=client and get("FastWorkers",client) or 2
    local game=data:gsub("\\","/"):gsub("/+$",""):match("^(%a:/.*)/[dD][aA][tT][aA]$")
    if not game then return end
    local open=pkg.loadlib(game.."/mods/"..folder.."/FrameLabWorld.dll","luaopen_framelab_prewarm")
    if open and open(workers) then G.print("[FrameLabLoading] V6 early pack requested") end
end
if G then G.pcall(prewarm) end
AddSimPostInit(function()
    if G.TheWorld and G.TheWorld.ismastersim and not G.rawget(G, "FrameLabSnapshot") then
        G.print("[FrameLab] 未启用。请检查 Windows 版本、LuaJIT2 和本模组的启动日志。")
    end
end)
