    -- 3833494568 registers its own cross-world connection handler in
    -- AddSimPostInit. Resolve this before the process-wide loader starts.
    local function migration_enabled(id,info,known)
        local getter=G.rawget(G,"GetModConfigData")
        if G.type(getter)=="function" then
            local ok,v=G.pcall(getter,"fast_migration",id,true)
            if ok and G.type(v)=="boolean" then return v end
        end
        local options=G.type(info)=="table" and G.rawget(info,"configuration_options")
        if G.type(options)=="table" then
            for _,opt in G.pairs(options) do
                if G.type(opt)=="table" and G.rawget(opt,"name")=="fast_migration" then
                    known=true
                    for _,k in G.ipairs({"saved_client","saved","default"}) do
                        local v=G.rawget(opt,k)
                        if G.type(v)=="boolean" then return v end
                    end
                end
            end
        end
        -- A known active peer whose config is unavailable can still
        -- register later. In 1.3.1 its migration switch defaults to on.
        if known then return true end
    end
    local function client_peer(id,key,flat,title,info)
        if not checked["render:"..key] then
            render_peer(id,key,flat,title,info)
            if compat.wild or G.type(info)=="table" and G.rawget(info,"configuration_options") then
                checked["render:"..key]=true
            end
        end
        local known_loader=key=="workshop-3833494568" or flat=="dstfastloading"
        if (known_loader or title=="快速加载") and not checked["migration:"..key] then
            local enabled=migration_enabled(id,info,known_loader)
            if enabled~=nil then
                checked["migration:"..key]=true
                compat.loading_peer=true
                if enabled then compat.peer_migration=true end
            end
        end
        if key=="workshop-3844633071" or flat=="dstanimationtween" or title=="dst动画补帧" or
           title=="dst动画补帧（768513本地适配）" then
            compat.tween=true
        end
        if flat:find("hypersmooth",1,true) or flat:find("240fps",1,true) or
           title:find("hypersmooth",1,true) or title:find("240fps",1,true) or title:find("240补帧",1,true) then
            compat.legacy=true
        end
    end
