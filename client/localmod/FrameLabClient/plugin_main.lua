-- Lua entry for the external mod API of DontStarveLuaJIT2 3.6.1.
-- Opens only the module bundled with the enabled owner. No files are installed.
local ctx = ...
local G = GLOBAL
local function skip(why)
    G.print("[FrameLab] 本地模组未启动，" .. G.tostring(why))
end
if not ctx or not ctx.has_luajit or not ctx.is_windows then return skip("需要 Windows x64 和 LuaJIT2") end
if ctx.is_client ~= true then return end
if G.rawget(G,"WORLDGEN_MAIN") ~= nil then return end
if G.rawget(G,"FrameLabSnapshot") or G.rawget(G,"c_framelab") or G.rawget(G,"c_framelab_sample") then return skip("检测到已运行的 FrameLab") end
local owner = ctx.mod_env
local folder = owner and G.rawget(owner, "modname")
if G.type(folder) ~= "string" or not folder:match("^[%w_%-]+$") then return skip("请保留英文模组文件夹名") end
local root
local workshop_id = folder:match("^workshop%-(%d+)$")
if workshop_id then
    local host = ctx.injector
    local getter = host and host.DS_LUAJIT_get_workshop_dir
    local workshop = G.type(getter)=="function" and getter()
    if G.type(workshop)=="string" and #workshop>0 then root=workshop:gsub("[/\\]+$","") .. "/" .. workshop_id end
else
    local cwd = G.rawget(G,"CWD")
    if G.type(cwd)=="string" then
        local game = cwd:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
        if game and game:match("^%a:/") then root = game.."/mods/"..folder end
    end
end
if not root then return skip("无法识别当前模组目录") end
local pkg = G.rawget(G,"package")
if not pkg or G.type(pkg.loadlib)~="function" then return skip("当前 LuaJIT2 未提供 package.loadlib") end
local entry, reason = pkg.loadlib(root.."/FrameLabClient.dll", "luaopen_framelab_dst_765779")
if G.type(entry)~="function" then return skip(reason or "缺少模组 DLL") end
local q = entry(ctx.is_client)
if G.type(q)~="function" then
    local reasons={
        [-1]="游戏映射范围不可读", [-5]="优化配置不兼容", [-8]="不支持当前多线程物理模式",
        [-9]="Lua 方法表布局不兼容", [-10]="物理步进特征码或虚表不匹配",
        [-14]="物理形状补丁点不匹配", [-17]="物理同步补丁点不匹配",
        [-19]="逻辑帧更新补丁点不匹配", [-26]="空间查询补丁点不匹配",
        [-28]="Lua 调用入口不匹配", [-29]="Lua 直调特征码不匹配",
        [-30]="脚本加载或解压入口不匹配", [-41]="着色器或动画上传入口不匹配",
        [-73]="服务端碰撞树调用点不匹配", [-18]="提交前补丁点发生变化或写入失败",
        [-37]="无法读取系统时钟", [-42]="缺少 Lua 事件接口", [-43]="注册 Lua 事件失败",
        [-44]="缺少 LuaJIT2 VM 接口", [-51]="已有其他 Lua 状态在使用本模组",
        [-54]="缺少 LuaJIT2 服务接口", [-55]="检测到重复的 FrameLab 插件",
        [-56]="缺少 Lua 事件订阅接口", [-57]="无法保留模组 DLL",
        [-58]="引擎初始化失败", [-59]="客户端与服务端模组不匹配", [-60]="绑定 Lua VM 失败",
    }
    local why = reasons[q] or (G.type(q)=="number" and "补丁特征码或安装条件不匹配" or "LuaJIT2 接口或 VM 布局不兼容")
    return skip(why..(q and "，代码 "..G.tostring(q) or ""))
end
local jit_status=require("jit").status
local fmt = G.string.format
print(fmt("[FrameLab] profile=765779 state=%d client=%d runtime=%d jit=%s features=%d sites=%d physics_mode=%d v=1.5.3 mod=1",
    q(0),q(16),q(36),G.tostring(jit_status()),q(14),q(15),q(58)))
if q(0) ~= 1 then return end
-- Mesh R2 is independent of the game's own animation resource option.
-- Read the local camera, never write to camera, physics or bloom settings.
local mesh_option,mesh_world,mesh_task,mesh_active=0,nil,nil,false
local function mesh_enable(enable)
    if mesh_active==enable then return end
    mesh_active=enable
    q(enable and 742 or 741)
end
local function mesh_tick()
    if not mesh_world or G.TheWorld~=mesh_world or not G.ThePlayer or mesh_world.ismastersim then
        mesh_enable(false)
        return
    end
    local cam=G.TheCamera
    local distance=cam and cam.distance
    local min_distance=mesh_option==2 and 76 or 100
    mesh_enable(mesh_option>0 and G.type(distance)=="number" and distance>=min_distance)
end
local function mesh_status()
    G.print(fmt("[FrameLab] mesh_option=%d requested=%d backend_status=%d merged=%.0f saved=%.0f builds=%.0f built_KiB=%.1f",
        mesh_option,q(743),q(744),q(745),q(746)-q(745),q(747),q(748)/1024))
end
local function mesh_install()
    local w=G.TheWorld
    if not w or w.ismastersim or mesh_world==w then return end
    if mesh_task then mesh_task:Cancel() mesh_task=nil end
    q(740)
    mesh_active=false
    mesh_world=w
    w:ListenForEvent("onremove",function()
        if mesh_world==w then
            mesh_world=nil
            mesh_task=nil
            mesh_active=false
            q(740)
        end
    end)
    mesh_task=w:DoPeriodicTask(.25,mesh_tick,0)
end
q(740)
local read_mesh=G.rawget(owner,"GetModConfigData")
if q(749)==3 and G.type(read_mesh)=="function" then
    local ok,value=G.pcall(read_mesh,"SceneryMesh",true)
    if ok and (value==1 or value==2) then mesh_option=value end
end
if mesh_option>0 then
    if G.type(AddSimPostInit)=="function" then AddSimPostInit(mesh_install) end
    if G.type(AddPlayerPostInit)=="function" then AddPlayerPostInit(mesh_install) end
end
G.print(fmt("[FrameLab] render=R2 render_paths=%d mesh_option=%d",q(749),mesh_option))
G.print(fmt("[FrameLab] heap_request=%d",q(91)))
if q(91)<0 then G.print("[FrameLab] 省内存启动参数不完整或清理失败，请核对启动选项。") end
if q(36)<1 then print("[FrameLab] VM check failed. Lua fast paths disabled.") end
if q(58)==2 then print("[FrameLab] Strict Bullet cap active. Motion and collision fidelity may change.") end
-- Limit opt.start to the player's VM after a client world has loaded.
-- In particular, do not change the front-end, a world generator, or the server.
local trace_cache=false
local tried=false
local function set_cache()
    if tried or q(60)~=1 or q(0)~=1 or q(16)~=1 or q(36)<1 or q(36)~=q(48) then return end
    if not G.TheWorld or G.TheWorld.ismastersim then return end
    tried=true
    local loaded,opt=G.pcall(require,"jit.opt")
    if loaded and G.type(opt)=="table" and G.type(opt.start)=="function" then
        trace_cache=G.pcall(opt.start,"maxtrace=16384","maxmcode=32768")
    end
    print("[FrameLab] client_cache="..(trace_cache and "16384/32768KiB" or "host"))
end
if q(60)==1 then
    if G.type(AddSimPostInit)=="function" then AddSimPostInit(set_cache) end
    if G.type(AddPlayerPostInit)=="function" then AddPlayerPostInit(set_cache) end
end

-- Client animation builds, indexed by the resource mask in animation_files.inc.
-- Opt into the stock renderer at registration only. No new assets, frame
-- callbacks, engine-wide mode changes, or persistent edits to prefab tables.
local batches={mode=0,registered=0,files=0,skipped=0}
local function setup_batches()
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

local function snapshot()
    local out={tick=G.TheSim:GetTick(),jit=jit_status(),trace_cache=trace_cache}
    out.mesh_option,out.mesh_requested,out.mesh_status=mesh_option,q(743),q(744)
    out.mesh_draws,out.mesh_replaced,out.mesh_builds,out.mesh_bytes=q(745),q(746),q(747),q(748)
    out.batch_mode,out.batch_files=batches.mode,batches.files
    out.batch_registered,out.batch_skipped=batches.registered,batches.skipped
    for k=0,79 do out[k]=q(k) end
    return out
end
local prev
local function memory_report()
    local private,rss=q(92),q(93)
    if private>=0 and rss>=0 then
        local gc,heap=G.rawget(G,"collectgarbage"),-1
        if G.type(gc)=="function" then
            local ok,value=G.pcall(gc,"count")
            if ok and G.type(value)=="number" then heap=value/1024 end
        end
        G.print(fmt("[FrameLab] Private=%.1f MiB WorkingSet=%.1f MiB Lua=%.1f MiB heap_request=%d",
            private,rss,heap,q(91)))
    end
end
local function report()
    mesh_status()
    memory_report()
    local s=snapshot()
    if prev then
        local ms=s[1]-prev[1]
        print(fmt("[FrameLab] client_ms=%.2f local_ticks=%.0f queries=%.0f direct=%.0f packets=%.0f uniforms=%.0f trimmed=%.0f bloom_culled=%.0f/%.0f",
            ms,s.tick-prev.tick,s[37]-prev[37],s[40]-prev[40],s[56]-prev[56],s[52]-prev[52],
            s[53]-prev[53],s[55]-prev[55],s[54]-prev[54]))
        print(fmt("[FrameLab] registered_empty=%.0f/%.0f skipped_candidates=%.0f/%.0f steps=%.0f skipped=%.0f",
            s[63]-prev[63],s[62]-prev[62],s[67]-prev[67],s[66]-prev[66],s[5]-prev[5],s[7]-prev[7]))
        print(fmt("[FrameLab] fast_render=%d packet_yields=%.0f wake_yields=%.0f resumed_bodies=%.0f native_order=%.0f",
            s[68],s[69]-prev[69],s[70]-prev[70],s[71]-prev[71],s[72]-prev[72]))
        print(fmt("[FrameLab] anim_frames=%.0f anim_uniforms=%.0f bone_uploads=%.0f vec4=%.0f/%.0f",
            s[75]-prev[75],s[77]-prev[77],s[76]-prev[76],s[78]-prev[78],s[79]-prev[79]))
    else
        print("[FrameLab] 开始记录客户端计数。过几秒再执行 c_framelab() 查看变化。")
    end
    print(fmt("[FrameLab] client=1 VM=%d jit=%s tag_index=%d trace_cache=%s mode=%d methods=%.0f/%.0f GUID_errors=%.0f v=1.5.3 mod=1",
        s[36],G.tostring(s.jit),s[61],G.tostring(s.trace_cache),s[58],s[59],s[42],s[47]))
    print(fmt("[FrameLab] batch_mode=%d builds=%d registrations=%d fallback=%d",
        s.batch_mode,s.batch_files,s.batch_registered,s.batch_skipped))
    prev=s
end
-- Optional, bounded measurement of wall-update intervals, never a GPU-present counter.
-- Attach only during the sampling window. Avoid per-frame diagnostic work otherwise.
local sampling
local function sample(seconds)
    local player=G.ThePlayer
    if not player or not player:IsValid() or not player.HUD or not G.TheWorld or G.TheWorld.ismastersim then
        print("[FrameLab] 进入世界后再启动本地采样。")
        return
    end
    if sampling and sampling.player==player then print("[FrameLab] 本地采样正在运行。") return end
    seconds=G.tonumber(seconds) or 10
    if not (seconds>=2 and seconds<=60) then print("[FrameLab] 采样时长为 2 到 60 秒。") return end
    local data={}
    local cmp={player=player}
    sampling=cmp
    local start,prev_ms
    local n,slow=0,0
    function cmp:OnWallUpdate(dt)
        local now=q(1)
        if player~=G.ThePlayer or not player:IsValid() or sampling~=cmp then
            if sampling==cmp then sampling=nil end
            player:StopWallUpdatingComponent(cmp)
            return
        end
        if not start then start=now prev_ms=now return end
        local ms=now-prev_ms
        prev_ms=now
        n=n+1
        data[n]=ms
        if ms>50 then slow=slow+1 end
        if now-start>=seconds*1000 or n>=65536 then
            sampling=nil
            player:StopWallUpdatingComponent(cmp)
            G.table.sort(data)
            print(fmt("[FrameLab] WallUpdate n=%d sec=%.3f client_hz=%.2f p99_ms=%.2f max_ms=%.2f gt50=%d",
                n,(now-start)/1000,1000*n/G.math.max(now-start,.0001),data[G.math.ceil(n*.99)],data[n],slow))
        end
    end
    player:StartWallUpdatingComponent(cmp)
    print(fmt("[FrameLab] 开始 %.1f 秒客户端更新采样。",seconds))
end
G.rawset(G,"FrameLabSnapshot",snapshot)
G.rawset(G,"c_framelab",report)
G.rawset(G,"c_framelab_sample",sample)
