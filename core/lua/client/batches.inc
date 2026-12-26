-- Client animation builds, indexed by the resource mask in animation_files.inc.
-- Opt into the stock renderer at registration only. No new assets, frame
-- callbacks, engine-wide mode changes, or persistent edits to prefab tables.
local batches={mode=0,registered=0,files=0,skipped=0}
local function setup_batches()
    if wild or tween or r3_selected or r3_at_start then return end
    local reg=G.rawget(G,"RegisterPrefabsImpl")
    local lookup=G.rawget(G,"softresolvefilepath")
    local getter=G.rawget(owner,"GetModConfigData")
    if q(16)~=1 or q(36)~=1 or q(48)~=1 or q(73)~=1 or G.rawget(G,"ALT_RENDERPATH")~=1
        or G.type(reg)~="function" or G.type(lookup)~="function" or G.type(getter)~="function" then return end
    local ok,mode=G.pcall(getter,"AnimationBatch",true)
    if not ok or (mode~=1 and mode~=2) then return end
    local mask=q(80)
    if mask<=0 or mask>2047 then return end
    local approved = {
        {"anim/spider_build.zip","anim/ds_spider_basic.zip","anim/ds_spider_boat_jump.zip","anim/ds_spider_parasite_death.zip"},
        {"anim/spider_warrior_build.zip","anim/ds_spider_basic.zip","anim/ds_spider_warrior.zip","anim/ds_spider_parasite_death.zip"},
        {"anim/bee_build.zip","anim/bee.zip"},
        {"anim/bee_angry_build.zip","anim/bee.zip"},
        {"anim/frog.zip"},
        {"anim/butterfly_basic.zip"},
        {"anim/bat_basic.zip"},
        {"anim/smallbird_basic.zip"},
        {"anim/penguin_build.zip","anim/penguin.zip"},
        {"anim/hound_ocean.zip","anim/hound_basic.zip","anim/hound_basic_water.zip"},
        {"anim/pig_build.zip","anim/ds_pig_basic.zip","anim/ds_pig_actions.zip","anim/ds_pig_attacks.zip"},
    }
    local shaders={"shaders/anim.ksh","shaders/anim_skinned.ksh",
        "shaders/anim_bloom.ksh","shaders/anim_bloom_skinned.ksh"}
    local eligible={}
    for i,row in G.ipairs(approved) do
        if (mode==1 or i<=2) and G.math.floor(mask/2^(i-1))%2==1 then
            eligible[row[1]]=row
            batches.files=batches.files+1
        end
    end
    if batches.files==0 then return end
    local function original(row,first)
        for _,path in G.ipairs(row) do
            if lookup(path,true,first)~=path then return false,path end
        end
        for _,path in G.ipairs(shaders) do
            if lookup(path,true,first)~=path then return false,path end
        end
        return true
    end
    local function register(prefab,resolve,...)
        local assets=G.type(prefab)=="table" and prefab.assets
        if G.type(assets)~="table" or G.type(resolve)~="function" then
            return reg(prefab,resolve,...)
        end
        local selected
        for _,a in G.ipairs(assets) do
            if G.type(a)=="table" and a.type=="ANIM" and a.param==nil and eligible[a.file] then
                local success,same,path=G.pcall(original,eligible[a.file],prefab.search_asset_first_path)
                if success and same then
                    selected=selected or {}
                    selected[a]=a.file
                else
                    batches.skipped=batches.skipped+1
                    if batches.skipped==1 then
                        G.print("[FrameLab] animation fallback "..G.tostring(path or a.file))
                    end
                end
            end
        end
        if not selected then return reg(prefab,resolve,...) end
        local tagged={}
        local function resolved(a,...)
            if selected[a]~=nil and a.type=="ANIM" and a.file==selected[a] and a.param==nil then
                tagged[#tagged+1]=a
                G.rawset(a,"param",1)
            end
            return ...
        end
        local function forward(p,a,...)
            return resolved(a,resolve(p,a,...))
        end
        local function finish(success,...)
            for _,a in G.ipairs(tagged) do
                if G.rawget(a,"param")==1 then G.rawset(a,"param",nil) end
            end
            if not success then G.error((...),0) end
            batches.registered=batches.registered+#tagged
            return ...
        end
        return finish(G.pcall(reg,prefab,forward,...))
    end
    G.rawset(G,"RegisterPrefabsImpl",register)
    batches.mode=mode
end
setup_batches()
G.print(fmt("[FrameLab] batch_mode=%d builds=%d mask=%d",batches.mode,batches.files,q(74)))
