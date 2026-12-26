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
    local owner, active = EntityScript, true
    local previous, orig = rawget(owner, "PushEvent_Internal"), owner.PushEvent_Internal
    local function guard(...)
        if not active then return orig(...) end
        return push_event_guarded(...)
    end
    rawset(owner, "PushEvent_Internal", guard)
    local ok, err = pcall(fn)
    -- A mod may have wrapped our temporary handler. Leave its wrapper
    -- installed and turn the captured guard into a transparent forwarder.
    active = false
    if rawget(owner, "PushEvent_Internal") == guard then
        rawset(owner, "PushEvent_Internal", previous)
    end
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

