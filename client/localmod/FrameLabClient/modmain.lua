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
    if open and open(workers,get("FastAssets",client),get("FastMemory",client)) then G.print("[FrameLabLoading] V8 early pack requested") end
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

-- 768736 and 768999 signal level changes only. Observe this local HUD only
-- while a storm is active. Do not synthesize network events or change vision.
local construct=G.rawget(owner,"AddClassPostConstruct")
local types=G.rawget(G,"STORM_TYPES")
local storm_build=G.tostring(G.rawget(G,"APP_VERSION"))
if G.type(construct)=="function" and G.type(types)=="table" and types.SANDSTORM and types.MOONSTORM
        and not G.rawget(G,"WORLDGEN_MAIN") and (storm_build=="768736" or storm_build=="768999") then
    construct("widgets/moonstormover",function(moon,player)
        local inst=moon.inst
        if not inst or moon._flStormCheck or not player or G.type(player.GetStormLevel)~="function"
            or G.type(inst.ListenForEvent)~="function" or G.type(inst.DoPeriodicTask)~="function" then return end
        local task,level,ticket,removed
        local function cancel(handle)
            if handle then G.pcall(function() handle:Cancel() end) end
        end
        local function stop()
            local old=task
            task,level,ticket=nil,nil,nil
            cancel(old)
        end
        local function check(current)
            local hud=player.HUD
            if G.ThePlayer~=player or not hud or hud.moonstormover~=moon then return stop() end
            local sand=hud.sandover
            if not sand or G.type(sand.FadeTo)~="function" or G.type(moon.FadeTo)~="function" then return stop() end
            local a=player:GetStormLevel(types.SANDSTORM)
            local b=player:GetStormLevel(types.MOONSTORM)
            if current~=ticket then return end
            if a==0 and b==0 then return stop() end
            -- Require the complete stale pair and an unchanged intensity.
            if (a==level and b==0 and moon.fadeto==level and sand.fadeto==0)
                or (b==level and a==0 and sand.fadeto==level and moon.fadeto==0) then
                local front=G.TheFrontEnd
                local instant=front and front.GetFadeLevel and front:GetFadeLevel()>=1 or false
                sand:FadeTo(a,instant)
                if current==ticket then moon:FadeTo(b,instant) end
            end
        end
        local function watch(_,data)
            if removed then return end
            local n=G.type(data)=="table" and data.level
            if G.type(n)~="number" or not (n>0 and n<=1) then return stop() end
            level=n
            if ticket then return end
            local current={}
            ticket=current
            local ok,handle=G.pcall(inst.DoPeriodicTask,inst,.5,function()
                if current~=ticket then return end
                if not G.pcall(check,current) and current==ticket then stop() end
            end)
            if current~=ticket then
                if ok then cancel(handle) end
            elseif ok and handle then
                task=handle
            else
                stop()
            end
        end
        moon._flStormCheck=true
        inst:ListenForEvent("stormlevel",watch,player)
        inst:ListenForEvent("onremove",function()
            removed=true
            stop()
        end)
        local ready,a,b=G.pcall(function()
            return player:GetStormLevel(types.SANDSTORM),player:GetStormLevel(types.MOONSTORM)
        end)
        if ready and G.type(a)=="number" and G.type(b)=="number" then
            watch(player,{level=a>0 and a or b})
        end
    end)
end
