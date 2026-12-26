-- The stock wrapper contains only GetPersistentString + its file callback.
-- Reuse that exact callback (including its scoped FrameLabSave reader), with
-- a request-local pcall around asynchronous completion. Never replace TheSim,
-- RunInSandbox or another mod's custom GetSaveDataFile.
local function shard_source(fn, line)
    if type(fn) ~= "function" then return false end
    local info = debug.getinfo(fn, "S")
    local path = info and info.source and info.source:gsub("\\", "/"):gsub("^@", "")
    return path and info.linedefined == line and
        (path == "scripts/shardindex.lua" or path:sub(-23) == "/scripts/shardindex.lua")
end
local function stock_reader()
    local method = ShardGameIndex and ShardGameIndex.GetSaveDataFile
    if not shard_source(method, 217) then return nil end
    local name, fn = debug.getupvalue(method, 1)
    if (name ~= "OnLoadSaveDataFile" and name ~= "") or not shard_source(fn, 196)
        or debug.getupvalue(method, 2) ~= nil then return nil end
    return fn
end
local function stable_tuning()
    return snapshot and snapshot.tuning_copies[snapshot.tuning] == TUNING
end

local REUSABLE_WORLDS = { forest = true, cave = true }
local uses_incompatible_mod
rawset(_G, "MigrateToServer", function(ip, port, password, netid)
    if migration then return end
    metrics.attempts=metrics.attempts+1
    if internals.DoInitGame == nil or snapshot == nil or not InGamePlay() or TheWorld == nil or TheWorld.ismastersim then
        bypassed("no_world")
        log("fallback to vanilla MigrateToServer")
        return orig_MigrateToServer(ip, port, password, netid)
    end
    local request = { phase="checking", world=TheWorld, ip=ip, port=port, password=password, netid=netid }
    migration = request
    stamp(request,"begin")
    local function fallback(reason)
        if migration ~= request then return end
        if not owns_scene(request, request.world) or not finish_request(request, reason) then return end
        return orig_MigrateToServer(ip, port, password, netid)
    end
    if rawget(_G, "FASTJUMP_FORCE_VANILLA") or reuse_disabled or snapshot.mod_config == nil or not owns_input()
        -- On the network client the live entity is "world" on both shards.
        -- The destination is checked separately against the saved map prefab.
        or (TheWorld.prefab~="world" and not REUSABLE_WORLDS[TheWorld.prefab])
        or not staticScheduler or not staticScheduler.ExecuteInTime
        or not ShardGameIndex or not ShardGameIndex.GetSaveDataFile then
        return fallback("incompatible_source")
    end
    local can_read, reader = pcall(stock_reader)
    if not can_read or not reader then return fallback("reader_unsupported") end
    if not stable_tuning() then return fallback("tuning_changed") end
    if not native_ready() then
        reuse_disabled = true
        return fallback("native_preflight")
    end
    local ok, incompatible = pcall(uses_incompatible_mod)
    if not ok or incompatible or not notify("CanReuse", TheWorld, "before", nil) then
        return fallback("source_veto")
    end
    if migration ~= request then return end
    if not notify("BeforeLeave", TheWorld) then return fallback("cleanup_failed") end
    if migration ~= request then return end
    if ThePlayer ~= nil and not pcall(SerializeUserSession, ThePlayer) then return fallback("save_failed") end
    if migration ~= request then return end
    log("MigrateToServer in place", ip, port)
    request.phase = "scheduled"
    if not next_step(request, do_switch) then return fallback("schedule_failed") end
end)

