-- DST FAST PLUGIN：跳转世界时不重建 Lua 虚拟机，只换世界。
-- 由 fastjump.dll 在 main.lua 跑完、Start 之前加载，参数由当前 VM 所属的原生宿主提供。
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
    while fn ~= nil do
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
        local fields = {}
        for k, v in next, t do
            local tv = type(v)
            if tv == "function" then
                fields[k] = v
                count = count + 1
            elseif depth > 0 then
                if tv == "table" then
                    visit(v, depth - 1)
                elseif tv == "userdata" then
                    visit_metatable(v, depth - 1)
                end
            end
        end
        if next(fields) ~= nil then
            funcs[t] = fields
        end
        visit_metatable(t, depth)
    end

    local global_fields = {}
    for k, v in next, _G do
        if not SNAPSHOT_SKIP_GLOBALS[k] then
            local tv = type(v)
            if tv == "function" then
                global_fields[k] = v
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

-- TUNING 里的表不一定属于 TUNING。EditedAnims 把自己的 mod 环境放在 TUNING.EDITED_ANIM.env，
-- 环境里的 GLOBAL 就是 _G：顺着拷贝会把整个全局表（21 个 mod 时 25 万张表）都放进快照，
-- 恢复时再按下标写回，快照后增删过元素的数组（比如制作栏分类）就整体错位，ModManager 的回调也被换回旧函数。
-- 所以只拷贝 TUNING 自己的数据：全局表、其他全局变量和模块指向的表、mod 环境、带元表的对象只记引用。
local function foreign_tables()
    local foreign = { [_G] = true }
    for _, v in next, _G do
        if type(v) == "table" and v ~= TUNING then
            foreign[v] = true
        end
    end
    for _, v in next, package.loaded do
        if type(v) == "table" then
            foreign[v] = true
        end
    end
    for _, env in ipairs(ModManager.mods) do
        foreign[env] = true
    end
    return foreign
end

local function copy_data_table(t, seen, foreign, copies)
    local copy = {}
    seen[t] = copy
    copies[copy] = t  -- restore the original object, including shared and cyclic references
    for k, v in next, t do
        if type(v) == "table" and not foreign[v] and debug.getmetatable(v) == nil then
            copy[k] = seen[v] or copy_data_table(v, seen, foreign, copies)
        else
            copy[k] = v
        end
    end
    return copy
end

-- Record only keys introduced by a world init. Late edits and one-shot
-- GamePostInit registrations must survive a round trip. No foreign table
-- is traversed, even if it replaces a nested table from the snapshot.
local function extra_fields()
    local out = {}
    for copy, t in next, snapshot.tuning_copies do
        for k in next, t do
            if rawget(copy, k) == nil then
                local keys = out[copy] or {}
                out[copy], keys[k] = keys, true
            end
        end
    end
    return out
end

local preserved_fields
local function keep_vm_fields(before)
    if not before or not preserved_fields then return end
    for copy, keys in next, extra_fields() do
        for k in next, keys do
            if not before[copy] or not before[copy][k] then
                local kept = preserved_fields[copy] or {}
                preserved_fields[copy], kept[k] = kept, true
            end
        end
    end
end

local function world_fields(before)
    local added = extra_fields()
    for copy, keys in next, before do
        if added[copy] then
            for k in next, keys do added[copy][k] = nil end
        end
    end
    return added
end

local function restore_data_table(t, copy, copies, seen, added)
    if seen[copy] then return end
    seen[copy] = true
    if t ~= copies[copy] then error("TUNING identity changed", 0) end
    local keys = added and added[copy]
    if keys then
        for k in next, keys do rawset(t, k, nil) end
    end
    for k, v in next, copy do
        local original = copies[v]
        if original then
            rawset(t, k, original)
            restore_data_table(original, v, copies, seen, added)
        else
            rawset(t, k, v)
        end
    end
end

-- TheInput 的事件处理器：世界和 HUD 注册的回调都闭包着旧实体，换世界时恢复到世界加载前的状态。
local INPUT_PROCESSORS = { "onkey", "onkeyup", "onkeydown", "onmousebutton", "position", "oncontrol", "ontextinput", "ongesture" }

local function copy_input_handlers()
    local copy = {}
    for _, name in ipairs(INPUT_PROCESSORS) do
        local processor = TheInput[name]
        if processor ~= nil then
            local events = {}
            for event, handlers in pairs(processor.events) do
                local set = {}
                for handler, v in pairs(handlers) do
                    set[handler] = v
                end
                events[event] = set
            end
            copy[name] = events
        end
    end
    return copy
end

local function restore_input_handlers(copy)
    for name, events in pairs(copy) do
        local fresh = {}
        for event, handlers in pairs(events) do
            local set = {}
            for handler, v in pairs(handlers) do
                set[handler] = v
            end
            fresh[event] = set
        end
        TheInput[name].events = fresh
    end
end

-- metaclass.lua 的 metatable_refs 是弱键表，但值强引用元表，元表又引用键（Lua 5.1 没有 ephemeron），
-- 所以 MetaClass 对象（典型是制作栏的排序器，连带整棵制作栏控件）永远不会被回收。
-- 原版每个 VM 只建一两次 HUD，看不出来；复用 VM 后每跳漏一份。
-- 表里的条目不能删（终结器运行时要用元表，删了会崩），只能切断循环：清空引用了已销毁控件的对象的内部数据。
require("metaclass")
local metaclass_refs = get_upvalue(MetaClass, "metatable_refs") or {}

local function references_dead_widget(data)
    for _, v in next, data do
        if type(v) == "table" then
            local inst = rawget(v, "inst")
            if type(inst) == "table" and inst.entity ~= nil and not inst.entity:IsValid() then
                return true
            end
        end
    end
    return false
end

local function release_metaclass_objects()
    local released = 0
    for _, mt in pairs(metaclass_refs) do
        if type(mt._) == "table" and references_dead_widget(mt._) then
            mt._ = {}
            released = released + 1
        end
    end
    return released
end

--------------------------------------------------------------------------
-- 旧界面的内存。控件之间通过 parent、children 和字段连成一棵树，只要有一个控件被留住（mod 的全局表、
-- 类的 upvalue、定时任务……路径有很多条），整棵树都释放不了，21 个 mod 时每跳约 116 MB。
-- 原版靠销毁 VM 回收。逐条切断路径不现实，这里清空已销毁控件的内容，被留住的只剩一个空壳。
-- 空壳吸收之后的所有调用，mod 留下的回调碰到它也不会报错。
--------------------------------------------------------------------------
local dead_widget_mt = {}
local dead_stub = setmetatable({}, dead_widget_mt)
local function no_parent() return nil end
dead_widget_mt.__index = function(_, key)
    -- 这两个返回空：沿着父控件往上找的循环才能结束。
    if key == "parent" then
        return nil
    elseif key == "GetParent" then
        return no_parent
    end
    return dead_stub
end
dead_widget_mt.__newindex = function() end
dead_widget_mt.__call = function() return dead_stub end
dead_widget_mt.__concat = function() return "" end
dead_widget_mt.__tostring = function() return "dead widget" end
dead_widget_mt.__unm = function() return 0 end
for _, op in ipairs({ "__add", "__sub", "__mul", "__div", "__mod", "__pow" }) do
    dead_widget_mt[op] = function() return 0 end
end

local function collect_widgets(widget, out)
    out[#out + 1] = widget
    local children = rawget(widget, "children")
    if type(children) == "table" then
        for _, child in next, children do
            collect_widgets(child, out)
        end
    end
    return out
end

local function hollow_widgets(widgets)
    local hollowed = 0
    for _, widget in ipairs(widgets) do
        local inst = rawget(widget, "inst")
        if inst == nil or inst.entity == nil or not inst.entity:IsValid() then
            for key in next, widget do
                rawset(widget, key, nil)
            end
            rawset(widget, "inst", inst)
            setmetatable(widget, dead_widget_mt)
            hollowed = hollowed + 1
        end
    end
    log("hollowed old HUD widgets", hollowed, "of", #widgets)
end

local hud_hooked = false
local function hook_player_hud()
    if hud_hooked then
        return
    end
    hud_hooked = true
    local PlayerHud = require("screens/playerhud")
    local orig_destroy = PlayerHud.OnDestroy
    PlayerHud.OnDestroy = function(self, ...)
        local widgets = collect_widgets(self, {})
        orig_destroy(self, ...)
        -- 放到下一帧：这一帧里 FrontEnd 和调用方可能还要用这个界面。
        staticScheduler:ExecuteInTime(0, function()
            hollow_widgets(widgets)
        end)
    end
end

local read_server_mod_config, hook_vm_sim_postinits

local function take_snapshot()
    hook_player_hud()
    local t0 = os.clock()
    local funcs, count = collect_function_fields()
    local tuning_copies = {}
    snapshot = {
        funcs = funcs,
        tuning = copy_data_table(TUNING, {}, foreign_tables(), tuning_copies),
        tuning_copies = tuning_copies,
        input = copy_input_handlers(),
        mod_config = read_server_mod_config(),
    }
    hook_vm_sim_postinits()
    log("snapshot", count, "functions, TUNING tables", GetTableSize(tuning_copies), "cpu", os.clock() - t0)
end

local function restore_snapshot()
    local t0 = os.clock()
    local changed = {}
    for t, fields in next, snapshot.funcs do
        for k, original in next, fields do
            local current = rawget(t, k)
            if current ~= original then
                table.insert(changed, { t, k, original, current })
                rawset(t, k, original)
            end
        end
    end
    restore_data_table(TUNING, snapshot.tuning, snapshot.tuning_copies, {}, snapshot.world_added)
    snapshot.world_added = nil
    restore_input_handlers(snapshot.input)
    log("restored", #changed, "patched functions, cpu", os.clock() - t0)
    return changed
end

local function reapply_guarded_patches(changed)
    local kept = 0
    for _, c in ipairs(changed) do
        if rawget(c[1], c[2]) == c[3] then
            rawset(c[1], c[2], c[4])
            kept = kept + 1
        end
    end
    log("kept", kept, "patches that were not reapplied by their mods")
end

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
    if tracking_world_tasks and id == nil then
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
    rawset(manager, "RemoveBadMod", function(_, modname)
        failed = true
        ClearLuaError()
        log("mod error during world re-init", modname)
    end)
    local ok, err = pcall(run_world_init, init_fn, ...)
    rawset(manager, "RemoveBadMod", previous)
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
    if snapshot ~= nil then
        for _, name in ipairs(INPUT_PROCESSORS) do
            if TheInput[name] == processor then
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
    local before = copy_input_handlers()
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
    local kept = 0
    for name, events in pairs(copy_input_handlers()) do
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
    if replaced_handlers > 0 and replaced_tick == GetStaticTick() then
        local events = kept_input_events(self)
        if events ~= nil then
            replaced_handlers = replaced_handlers - 1
            keep_input_handler(events, event, handler)
        end
    end
    return handler
end

--------------------------------------------------------------------------
local function capture_gamelogic(on_files_loaded)
    local on_purchase = get_upvalue(on_files_loaded, "OnUpdatePurchaseStateComplete")
    local do_reset = get_upvalue(on_purchase, "DoResetAction")
    local do_load_world_file = get_upvalue(do_reset, "DoLoadWorldFile")
    local do_init_game, index = get_upvalue(do_load_world_file, "DoInitGame")
    internals.UpgradeSaveFile = get_upvalue(do_load_world_file, "UpgradeSaveFile")
    internals.DoInitGame = do_init_game
    if do_init_game == nil or internals.UpgradeSaveFile == nil then
        log("failed to capture gamelogic internals, falling back to vanilla")
        internals.DoInitGame = nil
        return
    end
    -- 原版路径加载第一个世界时先记快照。upvalue 是共享的，换一次对所有闭包都生效。
    debug.setupvalue(do_load_world_file, index, function(...)
        take_snapshot()
        run_world_init(do_init_game, ...)
    end)
end

-- 蘑菇慕斯的 T 键控制台每次建界面都重算物品列表：全部 prefab 乘以十几个列表的线性查找，
-- 21 个 mod 时约 14 秒，占恢复玩家的绝大部分。结果在同一个 VM 里不变，只算一次。
local function cache_tmip_item_lists(item_list_control)
    local orig_init = item_list_control.Init
    local lists = nil
    item_list_control.Init = function(self)
        if lists == nil then
            orig_init(self)
            lists = self.list
        else
            self.list = lists
        end
    end
end

local orig_require = require
local shardindex_hooked = false
local tmip_hooked = false
rawset(_G, "require", function(name, ...)
    local result = orig_require(name, ...)
    if name == "TMIP/itemlistcontrol" and not tmip_hooked then
        tmip_hooked = true
        cache_tmip_item_lists(result)
    end
    if name == "shardindex" and not shardindex_hooked then
        shardindex_hooked = true
        local orig_load = ShardIndex.Load
        ShardIndex.Load = function(self, callback, ...)
            if callback ~= nil and internals.DoInitGame == nil then
                capture_gamelogic(callback)
            end
            return orig_load(self, callback, ...)
        end
    end
    return result
end)

--------------------------------------------------------------------------
-- 拆旧世界，分两步。
-- C 层默认 Map 的生命周期等于 Simulation：渲染时直接取 Map 组件池的第 0 个元素，
-- 很多地方还断言 Map 恰好只有一个。所以旧世界实体（带 Map）留到新地图下载完，
-- 再删除旧世界并在同一帧同步建新世界，中间没有渲染帧，C 层看到的 Map 始终只有一个。
--------------------------------------------------------------------------
local rpc_names = {
    "SendRPCToServer", "SendModRPCToServer", "SendRPCToClient",
    "SendModRPCToClient", "SendRPCToShard", "SendModRPCToShard",
}
local saved_rpc
local function save_rpc_functions()
    saved_rpc = {}
    for _, name in ipairs(rpc_names) do saved_rpc[name] = rawget(_G, name) end
end
local function restore_rpc_functions()
    if not saved_rpc then return end
    for _, name in ipairs(rpc_names) do rawset(_G, name, saved_rpc[name]) end
    saved_rpc = nil
end

--------------------------------------------------------------------------
-- 原版迁移时 VM 整个销毁，实体的回调不会运行。这里是逐个删除，mod 的回调会在它们从没遇到过的
-- 状态下运行：玩家实体这时已经被 C 层移除，ThePlayer 是 nil，而 Snapping tills 的 placer 回调
-- 直接读 ThePlayer.components。回调出错不能打断拆世界：Remove 中断后实体没有 Retire，C 层留着
-- 它，进 StartClient 时断言失败，游戏崩溃。所以每个回调单独保护，错误记进日志，接着拆。
--------------------------------------------------------------------------
local MAX_LOGGED_TEARDOWN_ERRORS = 10
local teardown_errors = 0

local function guarded(where, fn, ...)
    local ok, err = pcall(fn, ...)
    if not ok then
        teardown_errors = teardown_errors + 1
        if teardown_errors <= MAX_LOGGED_TEARDOWN_ERRORS then
            log("ignored error while removing the old world", where, err)
        end
    end
    return ok
end

local function push_to_stategraph_and_brain(self, event, data, immediate)
    if self.sg then
        if immediate then
            self.sg:HandleEvent(event, data)
        elseif self.sg:IsListeningForEvent(event) and SGManager:OnPushEvent(self.sg) then
            self.sg:PushEvent(event, data)
        end
    end
    if self.brain then
        self.brain:PushEvent(event, data)
    end
end

-- 和 EntityScript:PushEvent_Internal 的逻辑一样，只是一个回调出错不影响其他回调
local function push_event_guarded(self, event, data, immediate)
    local listeners = self.event_listeners and self.event_listeners[event]
    if listeners then
        local tocall = {}
        for _, fns in pairs(listeners) do
            for _, fn in ipairs(fns) do
                table.insert(tocall, fn)
            end
        end
        for _, fn in ipairs(tocall) do
            guarded(event, fn, self, data)
        end
    end
    guarded(event, push_to_stategraph_and_brain, self, event, data, immediate)
end

local function with_guarded_events(fn)
    local orig = EntityScript.PushEvent_Internal
    EntityScript.PushEvent_Internal = push_event_guarded
    local ok, err = pcall(fn)
    EntityScript.PushEvent_Internal = orig
    if not ok then
        error(err, 0)
    end
end

local function guard_method(owner, name, where)
    local fn = owner[name]
    if type(fn) == "function" then
        rawset(owner, name, function(...)
            guarded(where, fn, ...)
        end)
    end
end

-- Remove 除了发事件，还会调组件、replica 和实体自己的 OnRemoveEntity，子实体也一样。先都包上保护，
-- 这样每个钩子只运行一次，顺序和原版相同，一个出错不影响其他的，Remove 能走到最后的 Retire。
local function guard_remove_hooks(ent)
    for name, cmp in pairs(ent.components) do
        if type(cmp) == "table" then
            guard_method(cmp, "OnRemoveEntity", name)
        end
    end
    for name, cmp in pairs(rawget(ent.replica, "_")) do
        if type(cmp) == "table" then
            guard_method(cmp, "OnRemoveEntity", name)
        end
    end
    guard_method(ent, "OnRemoveEntity", ent.prefab or "entity")
    if ent.children then
        for child in pairs(ent.children) do
            guard_remove_hooks(child)
        end
    end
end

local function remove_entity(ent)
    guard_remove_hooks(ent)
    if guarded(ent.prefab or "entity", ent.Remove, ent) or not ent:IsValid() then
        return
    end
    -- 只有 mod 改了 Remove 本身才会到这里。不留没有 Retire 的实体，所以去掉所有回调再走一遍。
    ent.event_listeners = nil
    ent.components = {}
    rawset(ent.replica, "_", {})
    ent.OnRemoveEntity = nil
    if ent.children then
        local children = ent.children
        ent.children = nil
        for child in pairs(children) do
            child.parent = nil
            if child:IsValid() then
                remove_entity(child)
            end
        end
    end
    if not guarded("second Remove", ent.Remove, ent) and ent:IsValid() then
        guarded("Retire", ent.entity.Retire, ent.entity)
    end
end

-- ClearScreens 一个界面的 OnDestroy 出错时，这个界面还留在栈顶，去掉再继续
local function clear_screens()
    for _ = 0, #TheFrontEnd.screenstack do
        if guarded("ClearScreens", TheFrontEnd.ClearScreens, TheFrontEnd) then
            return
        end
        table.remove(TheFrontEnd.screenstack)
    end
end

-- TheSim:CreateEntity() 先注册 { Entity = 原生 userdata }，Lua 的 CreateEntity() 再用
-- EntityScript 覆盖它。mod 直接调原生接口时可能留下占位表，没有小写 entity 和 IsValid/Remove。
local function is_entity_script(ent)
    return type(ent) == "table" and ent.entity ~= nil
end

local function remove_native_placeholders(world_guid)
    local removed = 0
    for guid, ent in pairs(Ents) do
        if type(guid) == "number" and guid > world_guid and type(ent) == "table" and ent.entity == nil then
            local native = rawget(ent, "Entity")
            if type(native) == "userdata" and (not native:IsValid() or guarded("native entity", native.Retire, native)) then
                -- 没有 EntityScript 的回调，也没增加过 NumEnts，不能走 OnRemoveEntity。
                Ents[guid] = nil
                removed = removed + 1
            end
        end
    end
    return removed
end

local function teardown_entities()
    save_rpc_functions()
    guarded("DeactivateWorld", DeactivateWorld)

    if ThePlayer ~= nil then
        remove_entity(ThePlayer)
    end
    clear_screens()

    -- 世界加载之后创建的实体才属于这个世界。更早的（前端音效等）属于 VM，要留着；UI 控件也留着。
    local world = TheWorld
    local keep = { [world] = true }
    if world.minimap then keep[world.minimap] = true end
    if TheFocalPoint then keep[TheFocalPoint] = true end
    local to_remove = {}
    for guid, ent in pairs(Ents) do
        if type(guid) == "number" and guid > world.GUID and is_entity_script(ent) and not keep[ent] and ent.widget == nil then
            table.insert(to_remove, { guid = guid, ent = ent })
        end
    end
    for _, entry in ipairs(to_remove) do
        local ent = entry.ent
        -- 父实体或其他实体的回调可能已经删了它，先查注册表，避免再访问失效的 Lua 对象。
        if Ents[entry.guid] == ent and ent:IsValid() then
            remove_entity(ent)
        end
    end
    -- 世界期间创建、没挂到界面上的控件（比如 mod 缓存的列表项）原版随 VM 销毁，这里手动清掉。
    local orphan_widgets = {}
    for guid, ent in pairs(Ents) do
        if type(guid) == "number" and guid > world.GUID and is_entity_script(ent) and ent.widget ~= nil and ent.widget.parent == nil then
            table.insert(orphan_widgets, { guid = guid, ent = ent, widget = ent.widget })
        end
    end
    for _, entry in ipairs(orphan_widgets) do
        local ent, widget = entry.ent, entry.widget
        if Ents[entry.guid] == ent and ent:IsValid() and not guarded("orphan widget", widget.Kill, widget)
            and Ents[entry.guid] == ent and ent:IsValid() then
            remove_entity(ent)
        end
    end
    -- 正常实体的回调可能仍引用这些原生对象，等 Lua 清理全部结束再退役。
    -- 占位表也必须去掉：新世界的 PopulateWorld 会遍历 Ents 并访问 components。
    local native_removed = remove_native_placeholders(world.GUID)
    TheSim:StopAllSounds()
    log("removed entities", #to_remove, "orphan widgets", #orphan_widgets, "native placeholders", native_removed, "left", GetTableSize(Ents))
end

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
local function teardown_world()
    if TheWorld ~= nil then
        remove_entity(TheWorld)
        -- 世界的 OnRemoveEntity 负责清这个全局。mod 包了它又出错时清不掉，新世界就建不起来。
        TheWorld = nil
    end
    if not native_done(FlushEntities()) then error("entity flush failed", 0) end
    if not native_done(ClearCollisionMeshes()) then error("collision cleanup failed", 0) end
    if not native_done(ClearRoads()) then error("road cleanup failed", 0) end
    Roads = nil
    -- 积雪显示是 C 层全局开关，地上下雪时跳到洞穴不能带过去；新世界的 worldstate 会按需重新打开。
    TheSim:HandleAllSnowSymbols(false)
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
    -- 旧世界的 Lua 对象一次回收掉。此时屏幕是黑的，放在这里不影响体验。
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

--------------------------------------------------------------------------
-- 跳转流程
--------------------------------------------------------------------------
local migration
local callbacks = {}
local reuse_disabled = false
local function unregister(id)
    for i, row in ipairs(callbacks) do
        if row.id == id then
            table.remove(callbacks, i)
            return true
        end
    end
    return false
end
local function register(id, hooks)
    if type(id) ~= "string" or id == "" or type(hooks) ~= "table" then return false end
    local row = {id=id}
    for _, name in ipairs({"CanReuse", "BeforeLeave", "AfterEnter", "Fallback"}) do
        local fn = rawget(hooks, name)
        if fn ~= nil and type(fn) ~= "function" then return false end
        row[name] = fn
    end
    unregister(id)
    callbacks[#callbacks + 1] = row
    return true
end
local function notify(name, ...)
    -- A mod may replace or drop its registration inside a callback.
    local list = {}
    for i, row in ipairs(callbacks) do list[i] = row end
    local accepted = true
    for _, row in ipairs(list) do
        local fn = row[name]
        if fn then
            local ok, result = pcall(fn, ...)
            if not ok then log("callback failed", row.id, name, result) end
            if not ok or ((name == "CanReuse" or name == "AfterEnter") and result == false) then
                accepted = false
                if name == "CanReuse" then return false end
            end
        end
    end
    return accepted
end
local metrics = { attempts=0, successful=0, fallbacks=0, cave_success=0, forest_success=0, last="none", last_fallback="none", reasons={},
    map_reads=0, map_recoveries=0, map_errors=0, map_result="none", map_bytes=0, map_ms=0 }
-- A callback may arrive after another map has superseded it. Only publish
-- the matching transaction, never keep the old world, the file name or its text.
local function reader_status()
    local fn=rawget(_G,"FrameLabSaveStatus")
    if type(fn)=="function" then
        local ok,status=pcall(fn)
        if ok and type(status)=="table" then return status end
    end
end
local function track_map(request,failed)
    if migration~=request or request.read_recorded then return end
    request.read_recorded=true
    metrics.map_reads=metrics.map_reads+1
    metrics.map_ms=math.max(0,(os.clock()-request.read_start)*1000)
    metrics.map_result=failed and "read_failed" or "untracked"
    metrics.map_bytes=0
    if failed then metrics.map_errors=metrics.map_errors+1 end
    local current=reader_status()
    if current and request.serial and current.reads==request.serial+1 and
            type(current.last)=="table" and current.last.jump==true then
        local last=current.last
        metrics.map_result=last.result
        metrics.map_bytes=last.bytes
        if not failed and last.result=="recovered" then metrics.map_recoveries=metrics.map_recoveries+1 end
    end
end
local function bypassed(why)
    metrics.fallbacks=metrics.fallbacks+1
    metrics.last=why
    metrics.last_fallback=why
    metrics.reasons[why]=(metrics.reasons[why] or 0)+1
end
local function report_jump()
    local reasons={}
    for name,count in pairs(metrics.reasons) do reasons[name]=count end
    return {attempts=metrics.attempts, successful=metrics.successful, fallbacks=metrics.fallbacks,
        map_reads=metrics.map_reads, map_recoveries=metrics.map_recoveries, map_errors=metrics.map_errors,
        map_result=metrics.map_result, map_bytes=metrics.map_bytes, map_ms=metrics.map_ms,
        cave_success=metrics.cave_success, forest_success=metrics.forest_success, last_fallback=metrics.last_fallback,
        last=metrics.last, reasons=reasons, reuse_disabled=reuse_disabled, phase=migration and migration.phase or "idle"}
end
if rawget(_G, "DSTFastJump") == nil then
    rawset(_G, "DSTFastJump", {
        FrameLabOwner="framelab.windows.v6",
        Register=register, Unregister=unregister, Diagnostics=report_jump,
        Status=function() return migration and migration.phase or "idle" end,
    })
end
local function cancel_read(request)
    local task = request.read_timer
    request.read_timer = nil
    if task then pcall(function() task:Cancel() end) end
end
local function finish_request(request, reason, destination)
    if migration ~= request or request.phase == "finished" then return end
    request.phase = "finished"
    cancel_read(request)
    request.world, request.password = nil, nil
    if request.joined then ChatHistory.join_server = nil end
    if reason then
        bypassed(reason)
        log("leaving fast path", reason)
        notify("Fallback", reason)
    else
        -- Count confirmed destinations only, never a port, a source world or an attempted jump.
        if destination=="cave" then metrics.cave_success=metrics.cave_success+1
        elseif destination=="forest" then metrics.forest_success=metrics.forest_success+1 end
        metrics.successful=metrics.successful+1
        metrics.last="success"
    end
    migration = nil
end
local orig_MigrateToServer = MigrateToServer
local function fail_connect(request, reason)
    if migration ~= request then return end
    finish_request(request, reason)
    return OnNetworkDisconnect("ID_DST_USER_CONNECTION_FAILED", true)
end
local disconnect = rawget(_G, "OnNetworkDisconnect")
if type(disconnect) == "function" then
    rawset(_G, "OnNetworkDisconnect", function(...)
        if migration then finish_request(migration, "disconnect") end
        return disconnect(...)
    end)
end

local function finish_switch(request)
    if migration ~= request or request.phase ~= "draining" then return end
    request.phase = "joining"
    local ok, connected = pcall(function()
        if not native_done(FlushEntities()) then
            reuse_disabled = true
            return false
        end
        request.joined = true
        ChatHistory:JoinServer()
        ShowLoading()
        if migration ~= request then return false end
        request.phase = "connecting"
        local password = request.password
        request.password = nil
        return TheNet:StartClient(request.ip, request.port, nil, password, request.netid or "")
    end)
    if not ok or not connected then return fail_connect(request, "connect_failed") end
end

local function do_switch(request)
    if migration ~= request or request.phase ~= "scheduled" then return end
    if TheWorld ~= request.world then return finish_request(request, "world_changed") end
    request.phase = "leaving"
    teardown_errors = 0
    local ok, err = pcall(with_guarded_events, teardown_entities)
    restore_rpc_functions()
    if migration ~= request then return end
    if not ok then
        log("entity teardown failed", err)
        return fail_connect(request, "teardown_failed")
    end
    request.world = nil
    inGamePlay = false
    -- Wait for retired scene objects to drain before the explicit final flush.
    request.phase = "draining"
    if not pcall(function()
        staticScheduler:ExecuteInTime(0, function() finish_switch(request) end)
    end) then return fail_connect(request, "schedule_failed") end
end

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
    local function fallback(reason)
        if migration ~= request then return end
        finish_request(request, reason)
        return orig_MigrateToServer(ip, port, password, netid)
    end
    if rawget(_G, "FASTJUMP_FORCE_VANILLA") or reuse_disabled or snapshot.mod_config == nil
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
    log("MigrateToServer in place", ip, port)
    request.phase = "scheduled"
    if not pcall(function()
        staticScheduler:ExecuteInTime(0, function() do_switch(request) end)
    end) then return fallback("schedule_failed") end
end)

-- 调试用：从全局表和注册表遍历 Lua 堆，统计对象数量，并找出还被引用的已销毁实体及其引用路径。
local function find_heap_leaks()
    local t0 = os.clock()
    local seen = {}
    local queue = {}
    local qhead, qtail = 1, 0
    local n_tables, n_functions, n_threads = 0, 0, 0
    local dead_paths = {}
    local dead_count = 0
    local dead_by_prefab = {}
    local dead_roots = {}

    local function push(v, path)
        local tv = type(v)
        if (tv == "table" or tv == "function" or tv == "thread" or tv == "userdata") and not seen[v] then
            seen[v] = true
            qtail = qtail + 1
            queue[qtail] = { v, path }
        end
    end

    seen[seen] = true
    seen[queue] = true
    seen[dead_paths] = true
    push(_G, "_G")
    push(debug.getregistry(), "REG")

    while qhead <= qtail do
        local item = queue[qhead]
        queue[qhead] = nil
        qhead = qhead + 1
        local v, path = item[1], item[2]
        local tv = type(v)
        local short = #path < 160
        if tv == "table" then
            n_tables = n_tables + 1
            local guid = rawget(v, "GUID")
            local ent = rawget(v, "entity")
            if type(guid) == "number" and ent ~= nil and Ents[guid] ~= v then
                dead_count = dead_count + 1
                local prefab = tostring(rawget(v, "prefab"))
                dead_by_prefab[prefab] = (dead_by_prefab[prefab] or 0) + 1
                local root = path:match("^([^%.:@]+[%.:@]?[^%.:@%[]*)") or path
                dead_roots[root] = (dead_roots[root] or 0) + 1
            end
            for k, val in next, v do
                if short then
                    local ks = type(k) == "string" and k or ("[" .. type(k) .. "]")
                    push(val, path .. "." .. ks)
                    push(k, path .. ".<key>")
                else
                    push(val, path)
                    push(k, path)
                end
            end
            local mt = debug.getmetatable(v)
            if mt ~= nil then
                push(mt, path .. ".<mt>")
            end
        elseif tv == "function" then
            n_functions = n_functions + 1
            local i = 1
            while true do
                local name, val = debug.getupvalue(v, i)
                if name == nil then
                    break
                end
                push(val, short and (path .. ":" .. name) or path)
                i = i + 1
            end
            local env = debug.getfenv(v)
            if env ~= _G then
                push(env, short and (path .. ":<env>") or path)
            end
        elseif tv == "thread" then
            n_threads = n_threads + 1
            local level = 0
            while true do
                local info = debug.getinfo(v, level, "f")
                if info == nil then
                    break
                end
                push(info.func, path .. "@" .. level)
                local i = 1
                while true do
                    local name, val = debug.getlocal(v, level, i)
                    if name == nil then
                        break
                    end
                    push(val, short and (path .. "@" .. level .. ":" .. name) or path)
                    i = i + 1
                end
                level = level + 1
            end
        elseif tv == "userdata" then
            local mt = debug.getmetatable(v)
            if mt ~= nil then
                push(mt, path .. ".<umt>")
            end
            local env = debug.getfenv(v)
            if env ~= nil then
                push(env, path .. ".<uenv>")
            end
        end
    end

    log("heap tables", n_tables, "functions", n_functions, "threads", n_threads, "dead entities", dead_count, "walk cpu", os.clock() - t0)
    local prefabs = {}
    for k, v in pairs(dead_by_prefab) do
        table.insert(prefabs, { k, v })
    end
    table.sort(prefabs, function(a, b) return a[2] > b[2] end)
    local parts = {}
    for i = 1, math.min(12, #prefabs) do
        table.insert(parts, prefabs[i][1] .. "=" .. prefabs[i][2])
    end
    log("dead by prefab:", table.concat(parts, ","))
    local roots = {}
    for k, v in pairs(dead_roots) do
        table.insert(roots, { k, v })
    end
    table.sort(roots, function(a, b) return a[2] > b[2] end)
    for i = 1, math.min(40, #roots) do
        log("dead root:", roots[i][2], roots[i][1])
    end
end

internals.find_heap_leaks = find_heap_leaks

-- 调试用：按指令数采样 Lua 调用位置，从新世界建好统计到玩家出现，用来对比不同跳转次数下的热点。
local function start_lua_profile()
    local counts = {}
    local total = 0
    debug.sethook(function()
        local info = debug.getinfo(2, "Sl")
        if info ~= nil then
            local key = info.short_src .. ":" .. tostring(info.currentline)
            counts[key] = (counts[key] or 0) + 1
        end
        total = total + 1
        if total % 50 == 0 and ThePlayer ~= nil then
            debug.sethook()
            local rows = {}
            for k, v in pairs(counts) do
                table.insert(rows, { k, v })
            end
            table.sort(rows, function(a, b) return a[2] > b[2] end)
            log("profile samples", total)
            for i = 1, math.min(14, #rows) do
                log("profile", rows[i][2], rows[i][1])
            end
        end
    end, "", 200000)
end

local orig_LoadMapFile = LoadMapFile

-- 只有目标世界和当前 VM 的内容完全相同才能复用；否则走原版流程重建 VM（这时旧世界随 VM 一起销毁）。


-- 已知依赖全新 VM 的 mod 的目录名。启用了其中任何一个就走原版流程。
local INCOMPATIBLE_MODS = {}

-- 这些模块把实体存在局部变量里反复用，为了省调用不问它们还在不在：世界还在，它们就还在。
-- 插件拆了世界，模块却留着，再用就在 C 层崩溃（True Range+ 的 Transform:SetPosition）。
-- 原版每个世界都是新 VM，模块也是新的，所以这里也重新加载一遍。
local MODULES_TO_RELOAD = {
    ["workshop-3819645697"] = { "true_range/lines" }, -- True Range+
}

uses_incompatible_mod = function()
    for _, name in ipairs(ModManager.enabledmods) do
        if INCOMPATIBLE_MODS[name] then
            return name
        end
        -- 模块改了名就没法重新加载了，不能接着用旧的
        for _, module in ipairs(MODULES_TO_RELOAD[name] or {}) do
            if package.loaded[module] == nil then
                return name
            end
        end
    end
    return nil
end

-- 重新运行模块，结果放回原来的表：别的文件拿着的是这张表。新函数里引用的是新表，同一个局部变量
-- 的上值是共享的，改掉就都指向原来的表了。别人设进去的字段（比如 Lines.opacity）新模块没有，留着。
local function reload_module(name)
    local old = package.loaded[name]
    package.loaded[name] = nil
    local ok, fresh = pcall(require, name)
    package.loaded[name] = old
    if not ok or type(fresh) ~= "table" then
        log("cannot reload module", name, fresh)
        return false
    end
    for _, fn in pairs(fresh) do
        if type(fn) == "function" then
            local i = 1
            local upvalue_name, value = debug.getupvalue(fn, i)
            while upvalue_name ~= nil do
                if value == fresh then
                    debug.setupvalue(fn, i, old)
                end
                i = i + 1
                upvalue_name, value = debug.getupvalue(fn, i)
            end
        end
    end
    local recorded = snapshot.funcs[old]
    for k, v in pairs(fresh) do
        old[k] = v
        -- 下一次恢复快照时不能把旧函数放回来
        if recorded ~= nil and type(v) == "function" then
            recorded[k] = v
        end
    end
    return true
end

-- 返回没能重新加载的 mod 的名字
local function reload_stateful_modules()
    for _, name in ipairs(ModManager.enabledmods) do
        for _, module in ipairs(MODULES_TO_RELOAD[name] or {}) do
            if not reload_module(module) then
                return name
            end
        end
    end
    return nil
end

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
local function commit_assets(plan)
    if plan.old ~= plan.target then
        if TheSim:UnloadPrefabs({plan.old}) == false then error("world asset unload failed", 0) end
    end
    Settings.current_asset_set, Settings.last_asset_set = "BACKEND", "BACKEND"
    Settings.current_world_asset, Settings.last_world_asset = plan.target, plan.target
    Settings.current_world_specialevent, Settings.last_world_specialevent = plan.event, plan.event
    Settings.current_world_extraevents, Settings.last_world_extraevents = plan.extra, plan.extra
    log("world assets", plan.old, "->", plan.target)
end
local READ_TIMEOUT = 30

local function load_map_in_place(map_name, request)
    if migration ~= request or request.phase ~= "queued" then return end
    request.phase = "reading"
    log("loading map in place", map_name)
    local function fallback(reason)
        if migration ~= request then return end
        -- Once the old Map is gone, the vanilla LoadMapFile must use its
        -- synchronous branch. A portal fade could insert a frame with no Map.
        if request.phase == "restoring" then
            reuse_disabled, inGamePlay = true, true
        end
        finish_request(request, reason)
        return orig_LoadMapFile(map_name)
    end
    local function apply(savedata)
        local map = type(savedata) == "table" and savedata.map
        local target = type(map) == "table" and map.prefab
        if not REUSABLE_WORLDS[target] or rawget(_G, "FASTJUMP_FORCE_VANILLA") then return "unsupported_target" end
        local same_mods, differing_mod = same_mods_as_loaded()
        local config = read_server_mod_config()
        local config_diff = config and first_difference(snapshot.mod_config, config, "config")
        local over_memory = last_lua_kb ~= nil and last_lua_kb > baseline_lua_kb + MAX_LUA_GROWTH_KB
        local incompatible = uses_incompatible_mod()
        if not same_mods or not config or config_diff or over_memory or incompatible then
            log("cannot reuse VM", target, tostring(differing_mod), "config differs", tostring(config_diff),
                "over memory", over_memory, tostring(incompatible))
            return "incompatible_target"
        end
        if not notify("CanReuse", TheWorld, "target", target) then return "target_veto" end
        if migration ~= request then return end
        if type(savedata.meta) ~= "table" or (savedata.meta.saveversion ~= nil
            and type(savedata.meta.saveversion) ~= "number") then return "invalid_meta" end
        internals.UpgradeSaveFile(savedata)
        if not init_shape(savedata, target) then return "invalid_map" end
        local plan, why = asset_plan(savedata.map)
        if not plan then return why end
        if not stable_tuning() then return "tuning_changed" end
        if not native_ready() then
            reuse_disabled = true
            return "native_preflight"
        end
        if reload_stateful_modules() then return "module_reload_failed" end
        if migration ~= request then return end
        -- Keep the old map until the new resources are loaded. If teardown
        -- fails, drop just our extra load and keep the old asset bookkeeping.
        local switched = plan.target ~= plan.old
        if switched and TheSim:LoadPrefabs({plan.target}) == false then return "asset_load_failed" end
        if migration ~= request then
            if switched then pcall(TheSim.UnloadPrefabs, TheSim, {plan.target}) end
            return
        end
        request.phase = "restoring"
        local retired, failure = pcall(function()
            with_guarded_events(teardown_world)
            commit_assets(plan)
        end)
        if not retired then
            if switched then pcall(TheSim.UnloadPrefabs, TheSim, {plan.target}) end
            log("world cleanup failed", failure)
            return "cleanup_failed"
        end
        if teardown_errors > MAX_LOGGED_TEARDOWN_ERRORS then
            log("ignored errors while removing the old world, total", teardown_errors)
        end
        local cancelled = cancel_world_tasks()
        local changed = restore_snapshot()
        replaced_handlers, replaced_tick = 0, nil
        log("cancelled world tasks", cancelled)
        skip_one_time_init()
        local ok, complete = pcall(rerun_world_init, internals.DoInitGame, savedata, Profile)
        reapply_guarded_patches(changed)
        if not ok then error(complete, 0) end
        if not complete then return "mod_init_failed" end
        if migration ~= request then return end
        if not TheWorld then return "world_missing" end
        if not notify("AfterEnter", TheWorld) then return "after_enter_failed" end
        if migration ~= request then return end
        finish_request(request, nil, target)
        log("in-place world ready")
        if DEBUG == "profile" then start_lua_profile() end
    end
    local function loaded(savedata)
        if migration ~= request or request.phase ~= "reading" then return end
        cancel_read(request)
        track_map(request,false)
        request.phase = "validating"
        local ok, reason = pcall(apply, savedata)
        if not ok then
            log("fast load error", reason)
            reason = "load_failed"
        end
        if reason then return fallback(reason) end
    end
    local before=reader_status()
    request.serial=before and before.reads
    request.read_start=os.clock()
    local function failed(reason)
        if migration ~= request or request.phase ~= "reading" then return end
        track_map(request, true)
        return fallback(reason)
    end
    local function dispatch()
        local onload = stock_reader()
        if not onload then return failed("reader_unsupported") end
        request.read_timer = staticScheduler:ExecuteInTime(READ_TIMEOUT, function()
            request.read_timer = nil
            failed("read_timeout")
        end)
        if migration ~= request then return end
        if not request.read_timer then return failed("timer_unavailable") end
        TheSim:GetPersistentString(map_name, function(success, text)
            if migration ~= request or request.phase ~= "reading" then return end
            local ok, err = pcall(onload, map_name, loaded, success, text)
            if not ok then
                -- Errors in vanilla after handoff belong to vanilla.
                if migration ~= request then error(err, 0) end
                failed("read_failed")
            end
        end)
    end
    local ok, err = pcall(dispatch)
    if not ok then
        if migration ~= request then error(err, 0) end
        return failed("read_failed")
    end
end

rawset(_G, "LoadMapFile", function(map_name)
    local request = migration
    if not request then return orig_LoadMapFile(map_name) end
    if request.phase == "connecting" then
        request.phase, request.map = "queued", map_name
        if pcall(function()
            staticScheduler:ExecuteInTime(0, function() load_map_in_place(map_name, request) end)
        end) then return end
    elseif request.phase == "restoring" or request.phase == "finished" or request.map == map_name then
        return
    end
    -- A different map supersedes the pending load. Stale callbacks will see
    -- a different request identity and cannot destroy the new world.
    finish_request(request, "load_superseded")
    return orig_LoadMapFile(map_name)
end)

log("plugin loaded, reset_action=", tostring(Settings.reset_action), "addresses:", AddressStatus)
