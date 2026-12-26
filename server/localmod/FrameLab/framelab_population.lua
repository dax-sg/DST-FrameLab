-- Server-only, one population pass. No record, instance, GUID or event
-- callback is retained. Klei owns instantiation, save data and post-pass.
local G=GLOBAL
local raw,put,t,meta,protect=G.rawget,G.rawset,G.type,G.getmetatable,G.pcall
local dbg=raw(G,"debug")
local function stock(fn,file,first,last)
    if t(fn)~="function" or G.getfenv(fn)~=G then return false end
    local d=dbg.getinfo(fn,"S")
    if not d or d.what~="Lua" or d.linedefined~=first or d.lastlinedefined~=last then return false end
    local s=d.source:gsub("\\","/"):gsub("^@",""):gsub("^%./","")
    return s=="scripts/"..file or s:sub(-9-#file)=="/scripts/"..file and not s:find("/mods/",1,true)
end
return function(timer,register,finish_pack)
    if t(register)~="function" or not dbg or t(dbg.getinfo)~="function" or
        t(dbg.getupvalue)~="function" or t(dbg.setupvalue)~="function" then return end
    local cls=raw(G,"EntityScript")
    if t(cls)~="table" then return end
    local record,after=raw(G,"SpawnSaveRecord"),raw(cls,"LoadPostPass")
    if not stock(record,"mainfunctions.lua",464,510) or not stock(after,"entityscript.lua",1972,1985) then return end
    local alive,armed=true,false
    local start,elapsed,spawns,rows,lists=0,0,0,0,0
    local undo={}
    local function patch(owner,key,old,new)
        if raw(owner,key)~=old then return end
        undo[#undo+1]=function()
            if raw(owner,key)==new then put(owner,key,old) end
        end
        put(owner,key,new)
    end
    local function finish()
        if not alive then return end
        alive=false
        for i=#undo,1,-1 do protect(undo[i]) end
        undo={}
        -- Optional timing must never block LoadPostPass or hook removal.
        if armed then
            local ok,now=protect(timer,1)
            if ok and t(now)=="number" and now>=start then elapsed=now-start end
        end
    end
    local function install_names()
        local old=raw(G,"SpawnPrefab")
        if not stock(old,"mainfunctions.lua",429,437) or
            t(raw(G,"TrySpawnServerPooledFx"))~="function" then return end
        local str=G.string
        local find,sub=str.find,str.sub
        if dbg.getinfo(find,"S").what~="C" or dbg.getinfo(sub,"S").what~="C" then return end
        local function spawn(name,skin,skin_id,creator,custom)
            -- The original suffix pattern returns the whole string iff the
            -- name contains no slash. Leave skin validation and paths to DST.
            if alive and t(name)=="string" and not skin and G.string==str and
                str.find==find and str.sub==sub and not find(name,"/",1,true) then
                spawns=spawns+1
                return G.TrySpawnServerPooledFx(name) or G.Ents[G.TheSim:SpawnPrefab(name,skin,skin_id,creator,custom)]
            end
            return old(name,skin,skin_id,creator,custom)
        end
        patch(G,"SpawnPrefab",old,spawn)
    end
    local function install_events()
        local fn=raw(cls,"ListenForEvent")
        if not stock(fn,"entityscript.lua",1214,1229) then return end
        local name,old=dbg.getupvalue(fn,1)
        if name~="AddListener" or not stock(old,"entityscript.lua",1198,1212) then return end
        local lib=G.table
        local insert=lib.insert
        if dbg.getinfo(insert,"S").what~="C" then return end
        local function add(tbl,event,inst,callback)
            -- Source and destination receive two independent lists. Repeated
            -- listeners, custom tables and unusual arguments go through Klei.
            if alive and t(tbl)=="table" and meta(tbl)==nil and t(callback)=="function"
                and t(inst)=="table" and t(event)=="string" and G.table==lib and lib.insert==insert then
                local row=tbl[event]
                if row==nil then
                    tbl[event]={[inst]={callback}}
                    rows=rows+1
                    return
                elseif t(row)=="table" and meta(row)==nil and row[inst]==nil then
                    row[inst]={callback}
                    lists=lists+1
                    return
                end
            end
            return old(tbl,event,inst,callback)
        end
        undo[#undo+1]=function()
            if G.select(2,dbg.getupvalue(fn,1))==add then dbg.setupvalue(fn,1,old) end
        end
        dbg.setupvalue(fn,1,add)
    end
    local function post(...)
        finish()
        return after(...)
    end
    local function first(...)
        if alive and not armed and raw(G,"POPULATING")==true and raw(G,"SpawnSaveRecord")==first then
            put(G,"SpawnSaveRecord",record)
            -- The backend has finished requesting the base prefabs. Reclaim
            -- the script slab before the large entity population pass.
            if t(finish_pack)=="function" then protect(finish_pack);finish_pack=nil end
            if alive and raw(cls,"LoadPostPass")==after and G.EntityScript==cls then
                local ok,now=protect(timer,1)
                if alive and ok and t(now)=="number" and raw(cls,"LoadPostPass")==after and G.EntityScript==cls then
                    start,armed=now,true
                    patch(cls,"LoadPostPass",after,post)
                    protect(install_names)
                    protect(install_events)
                end
            end
        end
        return record(...)
    end
    local ok,accepted=protect(register,function()
        local through_init=alive
        finish()
        if armed then
            G.print("[FrameLabPopulate]",G.string.format(
                "spawns=%d rows=%d lists=%d elapsed_ms=%.3f boundary=%s",spawns,rows,lists,elapsed,
                through_init and "sim" or "post"))
        end
    end)
    -- A declined or inline registration has no future sim boundary.
    if not ok or accepted==false or not alive then return end
    patch(G,"SpawnSaveRecord",record,first)
end
