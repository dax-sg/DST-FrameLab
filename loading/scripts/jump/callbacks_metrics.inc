--------------------------------------------------------------------------
-- 跳转流程
--------------------------------------------------------------------------
local callbacks = {}
local reuse_disabled = false
local function unregister(id)
    for i, row in ipairs(callbacks) do
        if row.id == id then
            local next_list={}
            for j,value in ipairs(callbacks) do
                if j~=i then next_list[#next_list+1]=value end
            end
            callbacks=next_list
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
    local next_list={}
    for _,value in ipairs(callbacks) do
        if value.id~=id then next_list[#next_list+1]=value end
    end
    next_list[#next_list+1]=row
    callbacks=next_list
    return true
end
local function notify(name, ...)
    -- A mod may replace or drop its registration inside a callback.
    local list, request, world = callbacks, migration, TheWorld
    local accepted = true
    for _, row in ipairs(list) do
        local fn = row[name]
        if fn then
            local ok, result = pcall(fn, ...)
            if not ok then pcall(log, "callback failed", row.id, name, result) end
            -- OnNetworkDisconnect or a superseding map can finish a
            -- request inside any observer. Do not visit stale world hooks.
            if request ~= migration then return false end
            if request and name ~= "Fallback" and not owns_scene(request, world) then return false end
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
-- Fixed, request-local interval boundaries. Time is supplied by FrameLab's
-- QPC endpoint when present. No per-frame work and no new periodic tasks.
local function stamp(request,name)
    if migration~=request then return end
    if not request.times then
        if name~="begin" then return end
        local clock=rawget(_G,"FrameLabModuleMetric")
        if type(clock)~="function" then return end
        request.timer=clock
        request.times={}
    end
    if not request.timer then return end
    local ok,value=pcall(request.timer,1385)
    if not ok or type(value)~="number" or not (value>=0 and value<math.huge)
        or (request.previous and value<request.previous) then
        request.timer,request.times=nil,nil
        return
    end
    if request.previous then request.times[name]=value-request.previous end
    request.previous=value
end
local function publish_times(request,destination)
    if not request.times or not destination then return end
    local v=request.times
    -- Last complete record only. Never retain a player, session or address.
    v.target=destination
    metrics.timings=v
    log(string.format("P6 target=%s prepare=%.3f retire=%.3f drain=%.3f connect=%.3f queue=%.3f read=%.3f validate=%.3f assets=%.3f release=%.3f reset=%.3f init=%.3f enter=%.3f",
        destination,v.prepare or 0,v.retire or 0,v.drain or 0,v.connect or 0,v.queue or 0,v.read or 0,
        v.validate or 0,v.assets or 0,v.release or 0,v.reset or 0,v.init or 0,v.enter or 0))
end
-- A callback may arrive after another map has superseded it. Only publish
-- the matching transaction, never keep the old world, the file name or its text.
local function reader_status()
    local fn=rawget(_G,"FrameLabSaveStatus")
    if type(fn)=="function" then
        local ok,status=pcall(fn)
        if ok and type(status)=="table" then
            -- A foreign or older provider must not strand a map in validation.
            local reads=rawget(status,"reads")
            if type(reads)=="number" and reads>=0 and reads%1==0 then
                return reads,rawget(status,"last")
            end
        end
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
    if not request.serial then return end
    local reads,last=reader_status()
    if migration~=request or reads~=request.serial+1 or type(last)~="table" or rawget(last,"jump")~=true then return end
    local result,bytes=rawget(last,"result"),rawget(last,"bytes")
    if type(result)~="string" or type(bytes)~="number" or not (bytes>=0 and bytes%1==0) then return end
    metrics.map_result,metrics.map_bytes=result,bytes
    if not failed and result=="recovered" then metrics.map_recoveries=metrics.map_recoveries+1 end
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
    local times={}
    if metrics.timings then for k,v in pairs(metrics.timings) do times[k]=v end end
    return {last_timings=times,attempts=metrics.attempts, successful=metrics.successful, fallbacks=metrics.fallbacks,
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
