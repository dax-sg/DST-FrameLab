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

