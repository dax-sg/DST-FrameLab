local function active_mods()
    local manager,index=G.rawget(G,"ModManager"),G.rawget(G,"KnownModIndex")
    if G.type(manager)~="table" then manager={} end
    local checked={}
    local owner_id="@WORKSHOP@"
    local owner_name="@LOCAL@"
    local role="@TITLE@"
    local seen={}
@MIGRATION@
    local function inspect(id,info)
        if G.type(id)~="string" or id==folder then return end
        -- Revisit only a richer, distinct record. The same enabled mod can
        -- occur in four lists. A missing name must not hide later metadata.
        if checked[id] and (G.type(info)~="table" or seen[id]==info) then return end
        if not checked[id] and G.type(info)~="table" and index and G.type(index.GetModInfo)=="function" then
            local ok,found=G.pcall(index.GetModInfo,index,id)
            if ok then info=found end
        end
        checked[id]=true
        if G.type(info)=="table" then seen[id]=info end
        local name=G.type(info)=="table" and G.rawget(info,"name")
        local key=id:lower()
        local title=G.type(name)=="string" and name:lower():gsub("%s","") or ""
        local flat=key:gsub("[_%-%s]","")
        if key==owner_id or key==owner_name or title:find(role,1,true) then compat.duplicate=true end
        if key=="workshop-3853257361" or title=="starvejit" or flat=="starvejit" then compat.sj=true end
        if key=="workshop-3846243786" or title:find("快速进服与快速跳转",1,true) then compat.installer=true end
@PEER@
    end
    local function scan(list)
        if G.type(list)~="table" then return end
        for k,item in G.pairs(list) do
            if G.type(item)=="string" then inspect(item)
            elseif G.type(item)=="table" then inspect(G.rawget(item,"modname"),G.rawget(item,"modinfo"))
            elseif item==true then inspect(k) end
        end
    end
    if G.type(manager.GetEnabledModNames)=="function" then
        local ok,items=G.pcall(manager.GetEnabledModNames,manager)
        if ok then scan(items) end
    end
    scan(G.rawget(manager,"enabledmods"))
    scan(G.rawget(manager,"modnames"))
    scan(G.rawget(manager,"mods"))
@INDEX@
end
local roster_ok=G.pcall(active_mods)
local function notice(message) G.print("[FrameLabCompat] "..message) end
if not roster_ok then notice("无法完整读取启用列表，仍会校验原生入口") end
if compat.duplicate then notice("同一端有多份 FrameLab，只有先启动的一份生效，请关闭多余副本") end
if compat.sj then notice("已启用 StarveJIT 配套模组，请勿同时安装两套引擎优化") end
if compat.installer and not compat.external then notice("已启用快速进服安装包，独立 DLL 已加载时将让出加载入口") end
if compat.legacy then notice("发现 240FPS / HyperSmooth，请避免同时使用多套补帧工具") end
