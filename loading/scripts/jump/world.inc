-- 换世界并完整 GC 后的 Lua 内存：基线是第一次的值，用来判断 mod 泄漏是否超过上限。
local baseline_lua_kb = nil
local last_lua_kb = nil

local function native_done(result)
    return result == "ok" or result == "empty"
end
local function native_ready()
    if type(FlushEntities) ~= "function" or type(ClearCollisionMeshes) ~= "function"
        or type(ClearRoads) ~= "function" then return false end
    for _, op in ipairs({FlushEntities, ClearCollisionMeshes, ClearRoads}) do
        local ok, result = pcall(op, "check")
        if not ok or not native_done(result) then return false end
    end
    return true
end
local function teardown_world(request)
    local world = TheWorld
    if world ~= nil then
        remove_entity(world)
        -- Vanilla OnRemoveEntity normally clears TheWorld. A disconnect
        -- or a new world is different: stop before the native cleanup.
        if migration ~= request then return end
        if TheWorld ~= nil and not owns_scene(request, world) then return end
        -- 世界的 OnRemoveEntity 负责清这个全局。mod 包了它又出错时清不掉，新世界就建不起来。
        TheWorld = nil
    end
    if not native_done(FlushEntities()) then error("entity flush failed", 0) end
    if not owns_scene(request, nil) then return end
    if not native_done(ClearCollisionMeshes()) then error("collision cleanup failed", 0) end
    if not owns_scene(request, nil) then return end
    if not native_done(ClearRoads()) then error("road cleanup failed", 0) end
    if not owns_scene(request, nil) then return end
    Roads = nil
    -- 积雪显示是 C 层全局开关，地上下雪时跳到洞穴不能带过去；新世界的 worldstate 会按需重新打开。
    TheSim:HandleAllSnowSymbols(false)
    if not owns_scene(request, nil) then return end
    -- 原版每个 VM 只有一个相机实例，mod 包的函数（比如 Sweet House 的 Apply）捕获的就是它。换实例后
    -- C 层相机一直写旧实例的坐标，画面停在世界原点。所以留着实例，只把朝向、缩放和偏移恢复默认。
    TheCamera.target = nil
    TheCamera.headingtarget = nil
    TheCamera.lockdistance = nil
    TheCamera.time_since_zoom = nil
    TheCamera.extramaxdist = 0
    TheCamera.screenoffsetstack = {}
    TheCamera.updatelisteners = {}
    TheCamera.largeupdatelisteners = {}
    TheCamera:SetOnUpdateFn(nil)
    TheCamera:SetDefault()
    TheCamera:Snap()
    local metaclass_released = release_metaclass_objects()
    -- 粒子发射器都属于世界，个别已销毁的实体会因为休眠状态切换留在管理器里。
    EmitterManager.awakeEmitters = { limitedLifetimes = {}, infiniteLifetimes = {} }
    EmitterManager.sleepingEmitters = { limitedLifetimes = {}, infiniteLifetimes = {} }
    return metaclass_released
end

-- 仍只请求一次回收。先离开旧世界事件保护，取消全局任务并还原输入引用。
-- 宿主可延迟实际回收，下面的数值仅代表当前 Lua 堆，不能代替进程私有内存。
local function collect_retired_world(metaclass_released)
    local t0 = os.clock()
    collectgarbage("collect")
    local lua_kb = collectgarbage("count")
    baseline_lua_kb = baseline_lua_kb or lua_kb
    last_lua_kb = lua_kb
    log("old world removed, left", GetTableSize(Ents), "metaclass", metaclass_released, "luaKB", math.floor(lua_kb), "gc cpu", os.clock() - t0)
    if DEBUG == "walk" then
        internals.find_heap_leaks()
    end
end

-- 这些初始化只能做一次，数据跨世界不变，第二个世界起跳过。
local function skip_one_time_init()
    require("equipslotutil").Initialize = function() end
    require("worldtiledefs").Initialize = function() end
end

