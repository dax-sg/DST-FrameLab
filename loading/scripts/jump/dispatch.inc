rawset(_G, "LoadMapFile", function(map_name)
    local request = migration
    if not request then return orig_LoadMapFile(map_name) end
    if request.phase == "restoring" or request.phase == "finished" then return end
    if not owns_scene(request, request.world) then return end
    if request.phase == "connecting" then
        stamp(request,"connect")
        request.phase, request.map = "queued", map_name
        if next_step(request, function(r) load_map_in_place(map_name,r) end) then return end
        if not finish_request(request, "schedule_failed") then return end
        return orig_LoadMapFile(map_name)
    elseif request.map == map_name then
        return
    end
    -- A different map supersedes the pending load. Stale callbacks will see
    -- a different request identity and cannot destroy the new world.
    if not finish_request(request, "load_superseded") then return end
    return orig_LoadMapFile(map_name)
end)

log("plugin loaded, reset_action=", tostring(Settings.reset_action), "addresses:", AddressStatus)
