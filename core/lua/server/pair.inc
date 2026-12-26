    -- The dedicated host creates the named events only for an identifiable
    -- local Master/Caves pair. Do not run this during generation or migration.
    local function local_pair()
        if join~=1 or pending~="" or compat.duplicate or compat.sj or
            G.type(AddSimPostInit)~="function" or G.rawget(G,"WORLDGEN_MAIN")~=nil then return end
        local open=pkg.loadlib(dll,"luaopen_framelab_pair")
        if G.type(open)~="function" then return end
        local role,signal=open()
        if G.type(signal)~="function" then return end
        -- The ordinary first update is the unconditional cleanup boundary.
        -- On 768736 and 768999 DoInitGame also sends DoneLoading AFTER DoneLoadingMap.
        -- An intact stock call may wake our own local waiter at that point.
        local disarm,entered,closed
        local function finish(cmd)
            if closed then return end
            closed=true
            if disarm then disarm() end
            G.pcall(signal,cmd)
        end
        local function arm(world)
            if (game_build~=768736 and game_build~=768999) or standalone or profile~=0 then return end
            local raw,put,kind=G.rawget,G.rawset,G.type
            local old=raw(G,"NotifyLoadingState")
            local states,debug=raw(G,"LoadingStates"),raw(G,"debug")
            if kind(old)~="function" or kind(states)~="table" or raw(states,"DoneLoading")~=4 or
                kind(debug)~="table" or kind(debug.getinfo)~="function" then return end
            local info,env=debug.getinfo,G.getfenv
            local function stock(d,name,first,last)
                if not d or d.what~="Lua" or d.linedefined~=first or
                    d.lastlinedefined~=last or env(d.func)~=G then return false end
                local s=d.source:gsub("\\","/"):gsub("^@",""):gsub("^%./","")
                return s=="scripts/"..name
            end
            if info(info,"S").what~="C" or not stock(info(old,"Sf"),"mainfunctions.lua",2213,2248) then return end
            local ref=G.setmetatable({world},{__mode="v"})
            local notify
            disarm=function()
                if raw(G,"NotifyLoadingState")==notify then put(G,"NotifyLoadingState",old) end
                ref,disarm=nil,nil
            end
            local function done(...)
                if not closed then G.pcall(signal,"loaded") end
                return ...
            end
            notify=function(state,...)
                if disarm and state==4 and raw(G,"NotifyLoadingState")==notify and
                    ref[1] and raw(G,"TheWorld")==ref[1] and raw(G,"LoadingStates")==states and
                    raw(states,"DoneLoading")==4 then
                    local d=info(2,"Slf")
                    if d and d.currentline==1017 and stock(d,"gamelogic.lua",812,1020) then
                        disarm()
                        return done(old(state,...))
                    end
                end
                return old(state,...)
            end
            put(G,"NotifyLoadingState",notify)
        end
        local function enter()
            local w=G.rawget(G,"TheWorld")
            if not w or not w.ismastersim then return finish("cancel") end
            if role=="Master" and w.ismastershard then
                signal("post")
                local task=w:DoStaticTaskInTime(0,function() finish("tick") end)
                -- A foreign scheduler may run inline, decline or throw
                -- after enqueueing. Never rearm a closed gate.
                if not task then return finish("cancel") end
                if not closed then arm(w) end
            elseif role=="Caves" and w.ismastershard==false and w:HasTag("cave") then
                finish("await")
            else
                finish("cancel")
            end
        end
        local function initialize()
            if entered or closed then return end
            entered=true
            if not G.pcall(enter) then finish("cancel") end
        end
        local ok,accepted=G.pcall(AddSimPostInit,initialize)
        if not ok or accepted==false then finish("cancel") end
    end
    G.pcall(local_pair)
    if join==1 and pending=="" and not compat.duplicate and not compat.sj and profile==0 then
        local ok=G.pcall(function()
            ctx.import("framelab_population.lua")(q,AddSimPostInit,finish_pack)
        end)
        if not ok then G.print("[FrameLabPopulate] stock") end
    end
