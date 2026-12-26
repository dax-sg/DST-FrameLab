-- DST FAST PLUGIN：跳转世界时不重建 Lua 虚拟机，只换世界。
-- 由 FrameLabClient.dll 在 main.lua 完成后加载，使用本 VM 的宿主参数。
local FlushEntities, ClearRoads, ClearCollisionMeshes, ClearLuaError, DEBUG, AddressStatus = ...

if TheNet:IsDedicated() then
    return
end

local function log(...)
    print("[FastJump]", ...)
end

--------------------------------------------------------------------------
-- 取 gamelogic.lua 的局部函数：只能顺着闭包的 upvalue 拿到。
--------------------------------------------------------------------------
local function get_upvalue(fn, name)
    local i = 1
    while type(fn) == "function" do
        local n, v = debug.getupvalue(fn, i)
        if n == nil then
            return nil, nil
        elseif n == name then
            return v, i
        end
        i = i + 1
    end
end

local internals = {}

--------------------------------------------------------------------------
-- 世界初始化事务。
-- 原版每个世界都有全新的 VM，mod 在 AddSimPostInit、AddPrefabPostInit("world") 里给全局函数
-- 打补丁时不用考虑重复。VM 复用后再打一遍会叠加，甚至形成无限递归。所以：
--   1. 第一个世界初始化前记录全局函数和 TUNING 的快照；
--   2. 换世界时把被改过的函数恢复成快照值，让 mod 的补丁从干净状态重新打一遍；
--   3. 初始化结束后，还停留在快照值的函数说明 mod 用了“只打一次”的判断，把它上次的补丁放回去。
--------------------------------------------------------------------------
local SNAPSHOT_SKIP_GLOBALS = {
    Ents = true, AwakeEnts = true, UpdatingEnts = true, NewUpdatingEnts = true, StopUpdatingEnts = true,
    StaticUpdatingEnts = true, NewStaticUpdatingEnts = true, StopUpdatingComponents = true,
    WallUpdatingEnts = true, NewWallUpdatingEnts = true, AllPlayers = true,
    Prefabs = true, PREFABDEFINITIONS = true, STRINGS = true, TUNING = true,
    ModManager = true, KnownModIndex = true, TheWorld = true, ThePlayer = true,
    package = true, _G = true, DSTFastJump = true, DSTFastLoading = true,
}

local snapshot = nil

local function collect_function_fields()
    local funcs = {}
    local registry=debug.getregistry and debug.getregistry()
    local temporary=type(registry)=="table" and rawget(registry,"FrameLabStartupTransientV8")
    if type(temporary)~="table" then temporary=nil end
    local function baseline(v)
        local old=temporary and rawget(temporary,v)
        return type(old)=="function" and old or v
    end
    local seen = {}
    local count = 0
    local visit

    local function visit_metatable(v, depth)
        local mt = debug.getmetatable(v)
        if type(mt) == "table" then
            visit(mt, depth)
            if type(mt.__index) == "table" then
                visit(mt.__index, depth)
            end
        end
    end

    visit = function(t, depth)
        if seen[t] then
            return
        end
        seen[t] = true
        -- Most data-only tables contain no methods. Allocate lazily.
        local fields
        for k, v in next, t do
            local tv = type(v)
            if tv == "function" then
                if not fields then fields={} end
                fields[k] = baseline(v)
                count = count + 1
            elseif depth > 0 then
                if tv == "table" then
                    visit(v, depth - 1)
                elseif tv == "userdata" then
                    visit_metatable(v, depth - 1)
                end
            end
        end
        if fields then
            funcs[t] = fields
        end
        visit_metatable(t, depth)
    end

    local global_fields = {}
    for k, v in next, _G do
        if not SNAPSHOT_SKIP_GLOBALS[k] then
            local tv = type(v)
            if tv == "function" then
                global_fields[k] = baseline(v)
                count = count + 1
            elseif tv == "table" then
                visit(v, 2)
            elseif tv == "userdata" then
                visit_metatable(v, 2)
            end
        end
    end
    funcs[_G] = global_fields
    for _, mod in next, package.loaded do
        if type(mod) == "table" and mod ~= _G then
            visit(mod, 2)
        end
    end
    return funcs, count
end

