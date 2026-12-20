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
    local client=true
    if get("FastJoin",client)~=1 then return end
    local workers=client and get("FastWorkers",client) or 2
    local game=data:gsub("\\","/"):gsub("/+$",""):match("^(%a:/.*)/[dD][aA][tT][aA]$")
    if not game then return end
    local open=pkg.loadlib(game.."/mods/"..folder.."/FrameLabClient.dll","luaopen_framelab_prewarm")
    if open and open(workers,get("FastAssets",client),get("FastMemory",client)) then G.print("[FrameLabLoading] V7 early pack requested") end
end
if G then G.pcall(prewarm) end

-- Loaded by stock DST even when the external plugin never started.
local owner=G.getfenv(1)
local import=G.rawget(owner,"modimport")
if G.type(import)=="function" and G.rawget(G,"WORLDGEN_MAIN")==nil then
    G.rawset(owner,"FrameLabStatusRole","client")
    local ok,err=G.pcall(import,"framelab_health.lua")
    if not ok then G.print("[FrameLabHealth] "..G.tostring(err)) end
    if ok and G.rawget(owner,"FrameLabStatusUI") then
        ok,err=G.pcall(import,"framelab_panel.lua")
        if not ok then G.print("[FrameLabPanel] "..G.tostring(err)) end
    end
end
