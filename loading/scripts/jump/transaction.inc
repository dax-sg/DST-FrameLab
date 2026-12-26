local function cancel_read(request)
    local task = request.read_timer
    request.read_timer = nil
    if task then pcall(function() task:Cancel() end) end
end
-- Vanilla ExecuteInTime returns a task. Some wrappers can instead decline,
-- run inline, or retain a callback after cancellation. Give each stage a
-- one-shot token so none of those cases can strand or repeat a migration.
local function cancel_step(request)
    local step = request.step
    request.step = nil
    if step and step.task then pcall(function() step.task:Cancel() end) end
end
local function next_step(request, fn)
    local step = {}
    request.step = step
    local ok, task = pcall(function()
        return staticScheduler:ExecuteInTime(0, function()
            if migration ~= request or request.step ~= step then return end
            request.step = nil
            step.started = true
            return fn(request)
        end)
    end)
    if step.started then
        if not ok then error(task, 0) end
        return true
    end
    if migration ~= request or request.step ~= step then
        if ok and task then pcall(function() task:Cancel() end) end
        return true
    end
    if not ok or not task then
        request.step = nil
        return false
    end
    step.task = task
    return true
end
finish_request = function(request, reason, destination)
    if migration ~= request or request.phase == "finished" then return end
    local world = TheWorld
    request.phase = "finished"
    cancel_step(request)
    cancel_read(request)
    request.world, request.password, request.ip, request.netid, request.map = nil, nil, nil, nil, nil
    if request.joined and ChatHistory and TheWorld == world then ChatHistory.join_server = nil end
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
        stamp(request,"enter")
        if request.times then pcall(publish_times,request,destination) end
    end
    migration = nil
    -- Cancellation and observers can synchronously end the connection.
    -- The caller may hand off only if the same scene still owns the request.
    return not request.disconnected and TheWorld == world
end
local orig_MigrateToServer = MigrateToServer
local function fail_connect(request, reason)
    if migration ~= request then return end
    if not finish_request(request, reason) then return end
    return OnNetworkDisconnect("ID_DST_USER_CONNECTION_FAILED", true)
end
local disconnect = rawget(_G, "OnNetworkDisconnect")
if type(disconnect) == "function" then
    rawset(_G, "OnNetworkDisconnect", function(...)
        if migration then
            migration.disconnected = true
            finish_request(migration, "disconnect")
        end
        return disconnect(...)
    end)
end

local function finish_switch(request)
    if migration ~= request or request.phase ~= "draining" then return end
    if not owns_scene(request, request.world) then return end
    request.phase = "joining"
    local ok, connected = pcall(function()
        if not native_done(FlushEntities()) then
            reuse_disabled = true
            return false
        end
        if not owns_scene(request, request.world) then return false end
        request.joined = true
        ChatHistory:JoinServer()
        if not owns_scene(request, request.world) then return false end
        ShowLoading()
        if not owns_scene(request, request.world) then return false end
        stamp(request,"drain")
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
    stamp(request,"prepare")
    request.phase = "leaving"
    teardown_errors = 0
    local ok, err = pcall(with_guarded_events, teardown_entities)
    if migration ~= request then
        saved_rpc = nil
        return
    end
    restore_rpc_functions()
    if not ok then
        log("entity teardown failed", err)
        return fail_connect(request, "teardown_failed")
    end
    -- Keep the source identity across both scheduling and network I/O.
    -- It is dropped before old-world GC or on any terminal path.
    inGamePlay = false
    -- Wait for retired scene objects to drain before the explicit final flush.
    stamp(request,"retire")
    request.phase = "draining"
    if not next_step(request, finish_switch) then return fail_connect(request, "schedule_failed") end
end

