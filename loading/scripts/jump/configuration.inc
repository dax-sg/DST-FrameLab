-- 相同返回 nil，不同返回第一处差异的路径和两边的值，写进回退日志
local function first_difference(a, b, path)
    if type(a) ~= "table" or type(b) ~= "table" then
        if a == b then
            return nil
        end
        return path .. " " .. tostring(a) .. " -> " .. tostring(b)
    end
    for k, v in pairs(a) do
        local d = first_difference(v, b[k], path .. "." .. tostring(k))
        if d then
            return d
        end
    end
    for k, v in pairs(b) do
        if a[k] == nil then
            return path .. "." .. tostring(k) .. " nil -> " .. tostring(v)
        end
    end
    return nil
end

-- 服务器下发的 mod 配置。modmain 只在 VM 启动时读配置，配置不同就不能复用 VM。
read_server_mod_config = function()
    local listing = TheNet:GetServerListing()
    if listing == nil or listing.mods_config_data == nil or listing.mods_config_data == "" then return {} end
    if type(listing.mods_config_data) ~= "string" or type(RunInSandboxSafe) ~= "function" then return nil end
    local ran, ok, data = pcall(RunInSandboxSafe, listing.mods_config_data)
    if ran and ok and type(data) == "table" then return data end
    return nil
end

local function same_mods_as_loaded()
    local wanted = {}
    for _, name in ipairs(KnownModIndex:GetModsToLoad()) do
        wanted[name] = true
    end
    for _, name in ipairs(ModManager.enabledmods) do
        if not wanted[name] then
            return false, name
        end
        wanted[name] = nil
    end
    local extra = next(wanted)
    return extra == nil, extra
end

-- 内存安全阀：mod 把旧世界对象存在自己的局部表里时清不掉。累积超过这个值就走一次原版流程，重建 VM 回收。
local MAX_LUA_GROWTH_KB = 300 * 1024

-- DoInitGame requires these *after* stock upgrades, including for ordinary
-- network maps which did not need the bounded save reader.
local function init_shape(savedata, target)
    if type(savedata.meta) ~= "table" or type(savedata.ents) ~= "table" then return false end
    local map = savedata.map
    if type(map) ~= "table" or map.prefab ~= target or type(map.tiles) ~= "string"
        or type(map.width) ~= "number" or map.width <= 0 or map.width % 1 ~= 0
        or type(map.height) ~= "number" or map.height <= 0 or map.height % 1 ~= 0 then return false end
    local topo = map.topology
    return type(topo) == "table" and type(topo.ids) == "table" and type(topo.colours) == "table"
        and type(topo.nodes) == "table" and type(topo.edges) == "table" and topo.level_type
        and type(topo.overrides) == "table"
end

-- Match the BACKEND -> BACKEND delta in gamelogic.LoadAssets. A changed
-- active event set requires vanilla registration in a new VM. Do not re-run
-- global prefab and recipe registration against the current VM.
local function asset_plan(map)
    local old = Settings.last_world_asset
    if Settings.current_asset_set ~= "BACKEND" or Settings.last_asset_set ~= "BACKEND"
        or not REUSABLE_WORLDS[old] or old ~= Settings.current_world_asset
        or Settings.current_world_specialevent ~= Settings.last_world_specialevent
        or type(GetAllActiveEvents) ~= "function" or type(TheSim.LoadPrefabs) ~= "function"
        or type(TheSim.UnloadPrefabs) ~= "function" then return nil, "asset_state" end
    local override = map.topology.overrides.specialevent
    local event = override ~= "default" and override or WORLD_SPECIAL_EVENT
    local extra = {}
    local current = GetAllActiveEvents(Settings.current_world_specialevent, Settings.current_world_extraevents)
    local last = GetAllActiveEvents(Settings.last_world_specialevent, Settings.last_world_extraevents)
    local wanted = GetAllActiveEvents(event, extra)
    for k in pairs(last) do if not current[k] or not wanted[k] then return nil, "event_change" end end
    for k in pairs(current) do if not last[k] then return nil, "asset_state" end end
    for k in pairs(wanted) do if not last[k] then return nil, "event_change" end end
    return {old=old, target=map.prefab, event=event, extra=extra}
end
local function commit_assets(plan, request)
    if plan.old ~= plan.target then
        if TheSim:UnloadPrefabs({plan.old}) == false then error("world asset unload failed", 0) end
    end
    -- UnloadPrefabs can dispatch callbacks. Check again before publishing
    -- the new asset set or touching a replacement world's settings.
    if not owns_scene(request, nil) then return false end
    Settings.current_asset_set, Settings.last_asset_set = "BACKEND", "BACKEND"
    Settings.current_world_asset, Settings.last_world_asset = plan.target, plan.target
    Settings.current_world_specialevent, Settings.last_world_specialevent = plan.event, plan.event
    Settings.current_world_extraevents, Settings.last_world_extraevents = plan.extra, plan.extra
    log("world assets", plan.old, "->", plan.target)
    return true
end
