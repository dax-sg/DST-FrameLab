local read_server_mod_config, hook_vm_sim_postinits

local function take_snapshot()
    hook_player_hud()
    local t0 = os.clock()
    local funcs, count = collect_function_fields()
    local tuning_copies,input_owners = {},{}
    snapshot = {
        funcs = funcs,
        tuning = copy_data_table(TUNING, {}, foreign_tables(), tuning_copies),
        tuning_copies = tuning_copies,
        input = copy_input_handlers(input_owners),
        input_owners = input_owners,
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

