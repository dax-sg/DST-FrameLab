local READ_TIMEOUT = 30

local function load_map_in_place(map_name, request)
    if migration ~= request or request.phase ~= "queued" then return end
    local function source_live()
        return owns_scene(request, request.world)
    end
    if not source_live() then return end
    stamp(request,"queue")
    request.phase = "reading"
    log("loading map in place", map_name)
    local function fallback(reason)
        if migration ~= request then return end
        -- Once the old Map is gone, the vanilla LoadMapFile must use its
        -- synchronous branch. A portal fade could insert a frame with no Map.
        if request.phase == "restoring" then
            reuse_disabled, inGamePlay = true, true
        end
        if request.phase ~= "restoring" and not source_live() then return end
        if not finish_request(request, reason) then return end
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
        if not source_live() then return end
        if not notify("CanReuse", TheWorld, "target", target) then return "target_veto" end
        if migration ~= request then return end
        if type(savedata.meta) ~= "table" or (savedata.meta.saveversion ~= nil
            and type(savedata.meta.saveversion) ~= "number") then return "invalid_meta" end
        internals.UpgradeSaveFile(savedata)
        if not source_live() then return end
        if not init_shape(savedata, target) then return "invalid_map" end
        local plan, why = asset_plan(savedata.map)
        if not plan then return why end
        if not owns_input() then return "incompatible_target" end
        if not stable_tuning() then return "tuning_changed" end
        if not native_ready() then
            reuse_disabled = true
            return "native_preflight"
        end
        if not source_live() then return end
        if reload_stateful_modules() then return "module_reload_failed" end
        if not source_live() then return end
        -- Keep the old map until the new resources are loaded. If teardown
        -- fails, drop just our extra load and keep the old asset bookkeeping.
        stamp(request,"validate")
        local switched = plan.target ~= plan.old
        if switched and TheSim:LoadPrefabs({plan.target}) == false then return "asset_load_failed" end
        if not source_live() then
            if switched then pcall(TheSim.UnloadPrefabs, TheSim, {plan.target}) end
            return
        end
        stamp(request,"assets")
        request.phase = "restoring"
        local released, committed
        local retired, failure = pcall(function()
            with_guarded_events(function() released = teardown_world(request) end)
            if not owns_scene(request, nil) then return end
            request.world = nil
            committed = commit_assets(plan, request)
        end)
        if not committed then
            if switched then pcall(TheSim.UnloadPrefabs, TheSim, {plan.target}) end
            if not retired then
                log("world cleanup failed", failure)
                return "cleanup_failed"
            end
            return
        end
        if not owns_scene(request, nil) then return end
        if teardown_errors > MAX_LOGGED_TEARDOWN_ERRORS then
            log("ignored errors while removing the old world, total", teardown_errors)
        end
        stamp(request,"release")
        local cancelled = cancel_world_tasks()
        if not owns_scene(request, nil) then return end
        local changed = restore_snapshot()
        replaced_handlers, replaced_tick = 0, nil
        collect_retired_world(released)
        if not owns_scene(request, nil) then return end
        log("cancelled world tasks", cancelled)
        skip_one_time_init()
        stamp(request,"reset")
        if not owns_scene(request, nil) then return end
        local ok, complete = pcall(rerun_world_init, internals.DoInitGame, savedata, Profile)
        reapply_guarded_patches(changed)
        if not ok then error(complete, 0) end
        if not complete then return "mod_init_failed" end
        if migration ~= request then return end
        if not TheWorld then return "world_missing" end
        stamp(request,"init")
        if not notify("AfterEnter", TheWorld) then return "after_enter_failed" end
        if migration ~= request then return end
        finish_request(request, nil, target)
        log("in-place world ready")
        if DEBUG == "profile" then start_lua_profile() end
    end
    local function loaded(savedata)
        if migration ~= request or request.phase ~= "reading" then return end
        -- Claim completion before Cancel. A wrapped scheduler may call
        -- the timeout or disconnect synchronously while cancelling.
        request.phase = "validating"
        cancel_read(request)
        if not source_live() then return end
        stamp(request,"read")
        track_map(request,false)
        if not source_live() then return end
        local ok, reason = pcall(apply, savedata)
        if not ok then
            log("fast load error", reason)
            reason = "load_failed"
        end
        if reason then return fallback(reason) end
    end
    request.serial=reader_status()
    if not source_live() then return end
    request.read_start=os.clock()
    local function failed(reason)
        if migration ~= request or request.phase ~= "reading" then return end
        if not source_live() then return end
        track_map(request, true)
        return fallback(reason)
    end
    local function dispatch()
        local onload = stock_reader()
        if not onload then return failed("reader_unsupported") end
        local timer = staticScheduler:ExecuteInTime(READ_TIMEOUT, function()
            request.read_timer = nil
            failed("read_timeout")
        end)
        if not source_live() or request.phase ~= "reading" then
            if timer then pcall(function() timer:Cancel() end) end
            return
        end
        if not timer then return failed("timer_unavailable") end
        request.read_timer = timer
        TheSim:GetPersistentString(map_name, function(success, text)
            if migration ~= request or request.phase ~= "reading" then return end
            if not source_live() then return end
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

