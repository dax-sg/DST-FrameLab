-- Resolve the native owner before staging any renderer. DST may provide the
-- complete roster before the other mod's Lua environment is constructed.
-- Reading metadata never executes code in another mod or changes its config.
local function is_chinese(code)
    if G.type(code)~="string" then return false end
    code=code:lower():gsub("_","-")
    return code=="zh" or code=="zhr" or code=="zht" or code=="chs" or code=="cht"
        or code=="schinese" or code=="tchinese" or code=="chinese"
        or code:sub(1,3)=="zh-" or code=="chinese-simplified" or code=="chinese-traditional"
end
local function chinese_ui()
    local loc=G.rawget(G,"LOC")
    local code
    if G.type(loc)=="table" then
        local ok,v=G.pcall(function()
            local getter=loc.GetLocaleCode
            if G.type(getter)=="function" then return getter() end
        end)
        if ok then code=v end
    end
    local translator=G.rawget(G,"LanguageTranslator")
    local tr=G.type(translator)=="table" and G.rawget(translator,"defaultlang") or nil
    local env=G.rawget(G,"locale")
    if is_chinese(code) or is_chinese(tr) or is_chinese(env) then return true end
    local info=G.rawget(owner,"modinfo")
    return not code and not tr and not env and G.type(info)=="table" and G.rawget(info,"name")=="FrameLab · 客户端优化"
end
compat.chinese=chinese_ui()
local wild_id="autonoelle.render_batch"
local function manifest_id(id)
    -- Only candidate mods with a matching configuration key are inspected.
    -- Resolve a single, fixed file on the active host. Do not enumerate
    -- installed folders or read disabled subscriptions / arbitrary paths.
    local io,js=G.rawget(G,"io"),G.rawget(G,"json")
    if not io or G.type(io.open)~="function" or not js or G.type(js.decode)~="function" then return end
    local base
    local num=id:match("^workshop%-(%d+)$")
    if num and #num<=20 then
        local get=ctx.injector and ctx.injector.DS_LUAJIT_get_workshop_dir
        if G.type(get)=="function" then
            local dir=get()
            if G.type(dir)=="string" then base=dir:gsub("\\","/"):gsub("/+$","").."/"..num end
        end
    elseif id:match("^[%w_%-]+$") then
        local cwd=G.rawget(G,"CWD")
        local game=G.type(cwd)=="string" and cwd:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
        if game then base=game.."/mods/"..id end
    end
    if not base or not base:match("^%a:/") or base:find("//",1,true)
        or base:sub(3):find('[%c:*?"<>|]') or base:find("[%. ]/") then return end
    local file=io.open(base.."/plugin.json","rb")
    if not file then return end
    local ok,bytes=G.pcall(file.read,file,8193)
    file:close()
    if not ok or G.type(bytes)~="string" or #bytes>8192 then return end
    local spec=js.decode(bytes)
    if G.type(spec)=="table" then return G.rawget(spec,"id") end
end
local function render_peer(id,key,flat,title,info)
    -- Read only an enabled host. This is configured intent, not a claim
    -- about the desktop refresh rate or actual presentation cadence.
    if key=="workshop-3444078585" or flat=="dontstarveluajit2" then
        local get=G.rawget(G,"GetModConfigData")
        if G.type(get)=="function" then
            local ok,on=G.pcall(get,"EnableRenderFps",id,true)
            local got,fps=G.pcall(get,"TargetRenderFPS",id,true)
            if ok and on==false then compat.fps_target=0
            elseif ok and on==true and got and G.type(fps)=="number" and fps>=1 and fps<=1000 and fps%1==0 then
                compat.fps_target=fps
            end
        end
    end
    local meta=G.type(info)=="table" and info or {}
    local explicit=G.rawget(meta,"plugin_id")
    local spec=G.rawget(meta,"plugin")
    if G.type(spec)=="table" then explicit=G.rawget(spec,"id") or explicit end
    local source
    if key=="workshop-3858124859" then source="workshop"
    elseif key==wild_id or explicit==wild_id then source="manifest"
    elseif flat=="dstrenderbatch" or flat=="plugindstbatch" or flat=="wildrender"
        or title=="野生渲染加速" or title=="wildrender·nativerenderbooster" then source="mod" end
    local options=G.rawget(meta,"configuration_options")
    local opt
    if G.type(options)=="table" then
        for _,v in G.pairs(options) do
            if G.type(v)=="table" and G.rawget(v,"name")=="EnableRenderBatch" then opt=v break end
        end
    end
    if not source and not opt then return end
    local enabled
    local get=G.rawget(G,"GetModConfigData")
    if G.type(get)=="function" then
        local ok,v=G.pcall(get,"EnableRenderBatch",id,true)
        if ok and G.type(v)=="boolean" then enabled=v end
    end
    if enabled==nil and opt then
        for _,field in G.ipairs({"saved_client","saved","default"}) do
            local v=G.rawget(opt,field)
            if G.type(v)=="boolean" then enabled=v break end
        end
    end
    if enabled==false then
        if source then compat.wild_disabled=true end
        return
    end
    if not source then
        local ok,v=G.pcall(manifest_id,id)
        if ok and v==wild_id then source="manifest" end
    end
    if source then
        compat.wild=true
        compat.wild_source=compat.wild_source or source
    end
end
