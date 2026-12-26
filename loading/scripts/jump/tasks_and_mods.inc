--------------------------------------------------------------------------
-- 世界初始化期间创建、不绑定实体的全局任务（典型是 mod 在 SimPostInit 里开的定时器）。
-- 原版随 VM 销毁；这里在下一次世界初始化前取消，否则每跳一次就多一份。
--------------------------------------------------------------------------
local tracking_world_tasks = false
local world_tasks = {}

local Scheduler = getmetatable(scheduler)
local orig_ExecutePeriodic = Scheduler.ExecutePeriodic
Scheduler.ExecutePeriodic = function(self, period, fn, limit, initialdelay, id, ...)
    local task = orig_ExecutePeriodic(self, period, fn, limit, initialdelay, id, ...)
    if task and tracking_world_tasks and id == nil then
        world_tasks[task] = true
    end
    return task
end

local function cancel_world_tasks()
    local retired = world_tasks
    world_tasks = {}
    local count, failed = 0, false
    for task in pairs(retired) do
        if not pcall(function() task:Cancel() end) then failed = true end
        count = count + 1
    end
    if failed then error("failed to retire world task", 0) end
    return count
end

-- 世界初始化事务的统一入口：记录任务，结束后停止记录。
local function run_world_init(init_fn, ...)
    local previous, prior_fields = tracking_world_tasks, preserved_fields
    tracking_world_tasks, preserved_fields = true, extra_fields()
    local ok, err = pcall(init_fn, ...)
    local keep = preserved_fields
    tracking_world_tasks, preserved_fields = previous, prior_fields
    if not ok then error(err, 0) end
    snapshot.world_added = world_fields(keep)
end

-- Stock runmodfn reports a failed protected callback via RemoveBadMod.
-- Restore the manager even on exceptions. Never permanently disable a mod
-- based on a VM-reuse failure, or count a partial world as a success.
local function rerun_world_init(init_fn, ...)
    local manager, failed = ModManager, false
    local previous = rawget(manager, "RemoveBadMod")
    local original, active = manager.RemoveBadMod, true
    local function guard(...)
        if not active then return original(...) end
        local _, modname = ...
        failed = true
        ClearLuaError()
        log("mod error during world re-init", modname)
    end
    rawset(manager, "RemoveBadMod", guard)
    local ok, err = pcall(run_world_init, init_fn, ...)
    active = false
    if rawget(manager, "RemoveBadMod") == guard then
        rawset(manager, "RemoveBadMod", previous)
    end
    if not ok then error(err, 0) end
    return not failed and not rawget(_G, "global_error_widget")
end

--------------------------------------------------------------------------
-- GamePostInit（ModManager:SetPostEnv）每个 VM 只跑一次，不重跑，mod 常在这里做只该做一次的事。
-- 它在快照之后运行，做的事不在快照里，第一次换世界就没了，也没人再做一次：
-- - 按键回调：用 KeyBind 库的客户端 mod（比如 OB 视角重制版）跳转后快捷键失灵。
-- - 函数补丁：滤镜RR 只设置一次 PostProcessor，再把设置函数换成空函数。恢复快照后，新世界的
--   colourcube 用真函数把颜色写回去，之后空函数放回来，滤镜再也设不回来。
-- 这些都和 VM 同生命周期，加进快照，换世界时不动；开的定时任务也不算世界任务。
-- 世界初始化先打过的函数不算：那样会让世界的补丁每次多叠一层，还按原来的办法处理。
--------------------------------------------------------------------------
local function functions_patched_since_snapshot()
    local patched = {}
    for t, fields in next, snapshot.funcs do
        for k, original in next, fields do
            if rawget(t, k) ~= original then
                patched[t] = patched[t] or {}
                patched[t][k] = true
            end
        end
    end
    return patched
end

local function keep_new_function_patches(patched_before)
    local kept = 0
    for t, keys in next, functions_patched_since_snapshot() do
        for k in next, keys do
            if patched_before[t] == nil or not patched_before[t][k] then
                snapshot.funcs[t][k] = rawget(t, k)
                kept = kept + 1
            end
        end
    end
    return kept
end

-- 棱镜 datafix 的这个回调只注册食材、料理说明和跨 mod 的静态兼容数据，没有世界事件或任务。
-- 首次运行会清空 fns.ingredients，重跑不仅会 ipairs(nil)，还会重复追加料理说明和注册商品。
-- 只匹配该文件且仍有原始食材表的回调；棱镜其它 SimPostInit 仍在每个新世界正常运行。
hook_vm_sim_postinits = function()
    for _, name in ipairs(ModManager.enabledmods) do
        if name == "workshop-1392778117" then
            local mod = ModManager:GetMod(name)
            for i, fn in ipairs(mod.postinitfns.SimPostInit) do
                local info = debug.getinfo(fn, "S")
                local fns = get_upvalue(fn, "fns")
                if info.source:match("[/\\]scripts[/\\]datafix_legion%.lua$")
                    and type(fns) == "table" and type(fns.ingredients) == "table" then
                    local complete = false
                    mod.postinitfns.SimPostInit[i] = function(...)
                        if complete then
                            return
                        end
                        local before = functions_patched_since_snapshot()
                        local fields = preserved_fields and extra_fields()
                        fn(...)
                        keep_vm_fields(fields)
                        keep_new_function_patches(before)
                        complete = true
                    end
                end
            end
        end
    end
end

local function kept_input_events(processor)
    if snapshot and snapshot.input then
        for _, name in ipairs(INPUT_PROCESSORS) do
            if rawequal(snapshot.input_owners[name],processor) then
                return snapshot.input[name]
            end
        end
    end
end

local function keep_input_handler(events, event, handler)
    events[event] = events[event] or {}
    events[event][handler] = true
end

local orig_SetPostEnv = ModManager.SetPostEnv
ModManager.SetPostEnv = function(...)
    local before = owns_input() and copy_input_handlers()
    local patched_before = snapshot ~= nil and functions_patched_since_snapshot() or nil
    local vm_fields = preserved_fields and extra_fields()
    local was_tracking = tracking_world_tasks
    tracking_world_tasks = false
    local ok, err = pcall(orig_SetPostEnv, ...)
    tracking_world_tasks = was_tracking
    if not ok then error(err, 0) end
    keep_vm_fields(vm_fields)
    if snapshot == nil then
        return
    end
    local after = owns_input() and copy_input_handlers()
    if not before or not after then
        snapshot.input,snapshot.input_owners=nil,nil
        return
    end
    local kept = 0
    for name, events in pairs(after) do
        for event, handlers in pairs(events) do
            for handler in pairs(handlers) do
                if before[name][event] == nil or before[name][event][handler] == nil then
                    keep_input_handler(snapshot.input[name], event, handler)
                    kept = kept + 1
                end
            end
        end
    end
    log("kept from GamePostInit: input handlers", kept, "function patches", keep_new_function_patches(patched_before))
end

-- 在游戏里改键时，KeyBind 删掉旧回调，马上注册新的。新的要接替旧的留下来，否则跳转后又变回旧键。
local replaced_handlers, replaced_tick = 0, nil

local orig_RemoveHandler = EventProcessor.RemoveHandler
EventProcessor.RemoveHandler = function(self, handler)
    local events = handler ~= nil and kept_input_events(self) or nil
    if events ~= nil and events[handler.event] ~= nil and events[handler.event][handler] then
        events[handler.event][handler] = nil
        local tick = GetStaticTick()
        replaced_handlers = replaced_tick == tick and replaced_handlers + 1 or 1
        replaced_tick = tick
    end
    return orig_RemoveHandler(self, handler)
end

local orig_AddEventHandler = EventProcessor.AddEventHandler
EventProcessor.AddEventHandler = function(self, event, fn)
    local handler = orig_AddEventHandler(self, event, fn)
    if handler~=nil and replaced_handlers > 0 and replaced_tick == GetStaticTick() then
        local events = kept_input_events(self)
        if events ~= nil then
            replaced_handlers = replaced_handlers - 1
            keep_input_handler(events, event, handler)
        end
    end
    return handler
end

