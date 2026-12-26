    -- Some front-end loads expose KnownModIndex before manager.names.
    -- Do not treat a subscription as an enabled mod.
    local wild="workshop-3858124859"
    if index and not checked[wild] then
        local function is_set(method)
            local f=index[method]
            if G.type(f)=="function" then
                local ok,v=G.pcall(f,index,wild)
                return ok and v==true
            end
        end
        if (is_set("IsModEnabled") or is_set("IsModForceEnabled") or is_set("IsModTempEnabled"))
            and not is_set("IsModTempDisabled") then inspect(wild) end
    end
