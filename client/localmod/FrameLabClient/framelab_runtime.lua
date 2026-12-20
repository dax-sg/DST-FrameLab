-- Loaded by the LuaJIT2 package reader after the optional prewarm.
local ctx = ...
local G, owner = GLOBAL, ctx.mod_env
return function(pkg, dll, skip, join, jump, assets, workers, memory, profile, compat)
compat=compat or {}
local function tr(ch,en)
    return compat.chinese and ch or en
end
local entry, reason = pkg.loadlib(dll, "luaopen_framelab_dst")
-- Resolve both exports on the same DLL. The loader may be absent in an old
-- package. A failed loader must leave the normal FrameLab entry usable.
local fast_jump = false
local function start_loading()
    if compat.external then return "standalone-present" end
    local load = pkg.loadlib(dll, "luaopen_framelab_loading")
    if G.type(load) ~= "function" then return "unavailable" end
    local status, changed = load(join, jump, assets, workers, memory, profile)
    -- The process may have retained a different setting across ReloadSim.
    -- Bind cleanup to the actual installed owner in that case.
    if G.type(status)=="string" and status:find("jump=",1,true) then
        fast_jump=status:find("jump=1",1,true)~=nil
    else
        fast_jump=jump==1 and status~="standalone-present" and status~="disabled"
    end
    if G.type(status) == "string" and status ~= "" then return status, changed end
    return "invalid status"
end
local loading_ok, loading_status, pending = G.pcall(start_loading)
if G.type(pending)~="string" then pending="" end
if not loading_ok then loading_status = "initialization failed" end
G.rawset(G,"FrameLabLoadingStatus",function() return loading_status end)
local function connect_loader()
    if G.type(loading_status)~="string" or not loading_status:find("join=1",1,true) then return end
    local dbg=G.rawget(G,"debug")
    local reg=dbg and dbg.getregistry and dbg.getregistry()
    local connect=reg and G.rawget(reg,"DSTFastCatalogConnectV5")
    local gate=ctx.game_lua_injector
    if G.type(connect)=="function" and G.type(gate)=="table" then
        local raw,kind=G.rawget,G.type
        connect(function(path)
            local moves=raw(gate,"relocations")
            local patches=raw(gate,"injectors")
            return kind(moves)=="table" and kind(patches)=="table"
                and not raw(moves,path) and not raw(patches,path)
        end)
    end
    local instance=G.rawget(G,"DSTFastLoading")
    if G.type(instance)=="table" and G.type(instance.Diagnostics)=="function" then
        G.rawset(G,"FrameLabLoadingDiagnostics",instance.Diagnostics)
    end
end
local connected=G.pcall(connect_loader)
if not connected then G.print("[FrameLabLoading] policy unavailable, using host scripts") end
G.print("[FrameLabLoading]", loading_status)
-- RAM-only save recovery owns only stock public callbacks. It also works
-- if a future executable or an old native module is refused.
if G.rawget(G,"ShardIndex") or G.rawget(G,"SaveIndex") then
    local ok=G.pcall(function()
        local install=ctx.import("framelab_world.lua")
        install(compat.save_mode or 1,ctx.is_client==true)
    end)
    if not ok then G.print("[FrameLabSave] reader unavailable, keeping stock callbacks") end
end
local function portable(why,category,code)
    G.rawset(G,"FrameLabCompatibility",function()
        local fn=G.rawget(G,"FrameLabSaveStatus")
        local ok,state
        if G.type(fn)=="function" then ok,state=G.pcall(fn) end
        return {version="1.12.0",game_build=0,native=false,reason_code=category or "module",
            native_code=code,restart_required=pending~="",restart_options=pending,standalone=compat.external==true,duplicate=compat.duplicate==true,loading_peer=compat.loading_peer==true,jump_deferred=compat.jump_deferred==true,reason=G.tostring(why),loading=loading_status,
            save_state=ok and G.type(state)=="table" and state.state or "unavailable"}
    end)
    if category=="native-rejected" then return skip(why) end
    G.print("[FrameLabCompat] "..tr("原生入口未启用，保留可用的加载及存档路径。","Native inactive. Available loading and save paths remain enabled. ")..G.tostring(why))
end
if G.type(entry)~="function" then return portable(reason or "missing DLL export") end
local q = entry(ctx.is_client, compat.tween==true, compat.external==true, compat.r3==true, compat.r3_mask==true, compat.wild==true)
if q==nil then
    if loading_status:find("layout=public-lua",1,true) then
        return portable(tr("游戏映像未匹配支持的版本或仅启用了公开加载路径，请核对游戏版本及模组更新。",
            "Game executable not recognized or public-only loading selected. Check game and mod versions."),"game-layout")
    elseif loading_status:match("layout=layout%-%d+") then
        return portable(tr("游戏版本已识别，请检查 LuaJIT2 接口及 VM 初始化。",
            "Game build recognized. Check LuaJIT2 services and VM initialization."),"vm")
    end
    return portable(tr("未取得原生状态，请核对游戏版本和前置。","No native status. Check game build and LuaJIT2."),"unresolved")
end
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
    local code=G.type(q)=="number" and q or nil
    return portable(why..(code and "，代码 "..G.tostring(code) or ""),"native-rejected",code)
end
-- Native checks also cover the case where an unknown mod got there first.
local build=q(932)
local game_build=q(936) or 0
local disabled_mask,retries,last_rejection=q(937) or 0,q(938) or 0,q(939) or 0
if retries>0 then
    G.print("[FrameLabCompat] 原生功能已局部回退 / Partial fallback",disabled_mask,retries,last_rejection)
end
local code=q(930)
if G.type(code)~="number" or code<0 or code>255 then code=0 end
local function flagged(bit) return code%(bit*2)>=bit end
local function notice(message) G.print("[FrameLabCompat] "..message) end
if build and build>0 and build~=11200 then
    pending=pending=="" and "DLL" or pending..",DLL"
end
local function restart_notice()
    if pending=="" then return end
    notice("更改尚未生效，请完整退出并重启游戏。Restart the game to apply changes. "..pending)
end
local guarded=flagged(64)
local function wild_loaded()
    return flagged(128) or (build==11200 and q(928)==1)
end
local resident=wild_loaded()
local wild=guarded or resident or compat.wild==true
local wild_source=compat.wild_source or (resident and "dll" or guarded and "startup" or "none")
-- A VM reset cannot swap a native renderer. Keep the startup decision
-- latched until a full process restart, without editing saved preferences.
local late=wild and not guarded
local wild_seen=build==11200 and q(929)==1
local changed_owner=late or (guarded and not compat.wild and
    (wild_seen or compat.wild_disabled==true or not resident))
if changed_owner then pending=pending=="" and "WildRender" or pending..",WildRender" end
local function render_notice()
    if not wild then return end
    if late then
        notice(tr("野生渲染加速在本次启动后才启用。已停止请求合批，请完全退出并重启以切换渲染入口。",
            "WildRender changed after startup. Batch requests paused. Quit and relaunch to switch renderers."))
    else
        notice(tr("已为野生渲染加速让出绘制。暂停 R1 着色器与动画矩阵、R2、R3、旧合批和泛光优化。其余优化按原配置运行。",
            "Rendering reserved for WildRender. R1 shader and matrix hooks, R2, R3, legacy batching and bloom are paused. Other settings are unchanged."))
    end
    if not wild_loaded() then
        notice(tr("检测到配置，但未见野生渲染加速 DLL。请核对前置和启用选项并完整重启。目前未确认合批生效。",
            "WildRender is configured but its DLL is not loaded. Check the host and enabled mods, then relaunch. Batching is unconfirmed."))
    end
    if guarded then
        notice(tr("实体创建和需游戏分配内存的查询沿用原版路径。内存预读和常规空间查询独立运行。",
            "The game handles entity creation and queries that need the game allocator. RAM prefetch and regular spatial queries remain independent."))
    end
    G.print("[FrameLabCompat] WildRender source="..wild_source.." dll="..G.tostring(wild_loaded())
        .." render_deferred="..G.tostring(guarded).." loading="..loading_status)
end
render_notice()
local tween=compat.tween or flagged(1)
local standalone=compat.external or flagged(32) or loading_status=="standalone-present"
if tween then notice(tr("检测到 DST动画补帧，已保留其绘制入口。运行状态可用 c_framelab() 查看。",
    "Animation Tween detected. Its draw path is reserved. Use c_framelab() to check runtime status.")) end
-- The mod may be listed even if it declined this game version. Resolve its
-- public API at query time. Do not poll GetStats (it can print or run Lua)
-- from snapshots, rendering, world reset or the simulation loop.
local function tween_reader()
    local api=G.rawget(G,"DST_ANIMATION_TWEEN")
    local fn=G.type(api)=="table" and G.rawget(api,"GetStats")
    if G.type(fn)=="function" then return fn end
end
local function read_tween()
    local fn=tween_reader()
    if not fn then return tween and "no-api" or "not-detected" end
    local ok,s=G.pcall(fn)
    if not ok or G.type(s)~="table" then return "unavailable" end
    local installed,enabled=G.rawget(s,"installed"),G.rawget(s,"enabled")
    if installed==false then return "not-installed" end
    if installed~=true or G.type(enabled)~="boolean" then return "unavailable" end
    return enabled and "active" or "disabled",s
end
local function tween_status()
    local status=read_tween()
    return status
end
G.rawset(G,"FrameLabTweenStatus",tween_status)
if flagged(2) then notice("动画绘制入口不可用，已让出绘制、R2 和动画批处理") end
if flagged(4) then notice("着色器入口不可用，已跳过着色器缓存及相关绘制优化") end
if flagged(8) then notice("泛光绘制入口不可用，已跳过泛光剔除") end
if flagged(16) then notice("游戏目录中已加载额外代理 DLL，请核对旧补帧、StarveJIT 或独立加速器的安装情况，未修改文件") end
if standalone then notice("独立快速进服或快速跳转正在运行，内置加载器已让出入口") end
-- The rendering thread honours activation at the next present boundary.
-- The R3 controller never touches DrawAnimFrame or drives the tween clock.
local r3_selected=compat.r3==true
local r3_at_start=build==11200 and q(934)==1
local r3_installed=build==11200 and q(953)==1
local r3_changed=build==11200 and (r3_selected~=r3_at_start or (compat.r3_mask==true)~=(q(944)==1))
if r3_changed then
    pending=pending=="" and "R3Batch" or pending..",R3Batch"
    if r3_installed and not r3_selected then q(949) end
end
if wild and r3_installed and not r3_changed then q(949) end
restart_notice()
local r3_allowed=not wild and r3_selected and r3_installed and not r3_changed
local function r3_ready(status)
    return r3_allowed and (status or q(950) or 0)>0
end
local r3_world,r3_listener,r3_paused
local function r3_leave(w,reuse_context)
    if r3_world and (not w or w==r3_world) then
        r3_world=nil
        -- An in-place migration keeps this renderer and its live GL buffers.
        -- Pause submissions, clear per-world geometry and shader state, and
        -- retain only the immutable ES2 uploads tracked in this context.
        if not reuse_context or q(952)~=1 then q(949) end
    end
end
local function r3_attach()
    local w=G.TheWorld
    if not r3_ready() or not w or w.ismastersim or w==r3_world or G.type(w.ListenForEvent)~="function" then return end
    r3_leave()
    r3_world=w
    if tween and not tween_reader() then
        notice("DST动画补帧未提供运行接口，请检查其版本和初始化日志。R3 继续使用游戏提交的动画。")
    end
    if r3_listener~=w then
        r3_listener,r3_paused=w,false
        w:ListenForEvent("onremove",function()
            if r3_listener==w then r3_listener=nil end
            r3_leave(w)
        end)
    end
    q(r3_paused and 952 or 951)
end
local function r3_control(enable)
    if not r3_ready() or not r3_world or G.TheWorld~=r3_world or G.type(enable)~="boolean" then return false end
    if q(enable and 951 or 952)~=1 then return false end
    r3_paused=not enable
    return true
end
if r3_ready() then
    if G.type(AddSimPostInit)=="function" then AddSimPostInit(r3_attach) end
    if G.type(AddPlayerPostInit)=="function" then AddPlayerPostInit(r3_attach) end
elseif r3_selected and not r3_changed and not wild then
    if q(950)==-9 then
        notice("R3 缺少图形接口。在 LuaJIT2 中选择 Vulkan 或 D3D11 后完整重启。当前已回退")
    else
        notice("R3 未接管绘制，保留游戏原有路径。请检查前置、后端和其他渲染插件")
    end
end
local r3_keys={"input","batches","saved","skinned","bloom","multi_texture","multi_material",
    "transparent","native","replayed","hits","misses","evictions","invalidations","frames",
    "p50_us","p95_us","slots","cache_bytes","texture_breaks","state_breaks","capacity_breaks",
    "failures","unsupported","buffer_fallback","layout_fallback","singles","repeated_geometry",
    "shader_fallback","transparent_candidates","barriers","skinned_input","bloom_input",
    "source_switches","captures","submit_us","geometry_hits","geometry_misses","masked","stable_state"}
local function render_stats()
    local status=q(950) or 0
    local ready=r3_ready(status)
    local s={gles=q(943) or 0,mask_opt=q(944)==1,selected=r3_selected,installed=r3_installed,startup_selected=r3_at_start,
        restart_required=r3_changed or changed_owner,render_deferred=guarded,wildrender=wild,ready=ready,tween=tween,tween_api=tween_reader()~=nil,
        status=status,requested=ready and q(954)==1,mesh_hits=q(955) or 0,mesh_evicted=q(956) or 0,
        mesh_idle=q(957) or 0,mesh_invalid=q(958) or 0,mesh_full=q(959) or 0}
    for i,k in G.ipairs(r3_keys) do s[k]=q(959+i) or 0 end
    return s
end
-- Manual diagnostics only. Two samples must span real output in the same
-- world and API instance. Stale, reset or incomplete counters never pass.
local joint_worlds=G.setmetatable({},{__mode="k"})
local function token(object)
    if not object then return nil end
    local value=joint_worlds[object]
    if not value then value={} joint_worlds[object]=value end
    return value
end
local function valid_counter(n)
    return G.type(n)=="number" and n>=0 and n<9007199254740992 and n%1==0
end
local function tween_sample(previous)
    local state,stats=read_tween()
    local now={state=state,joint_active=false,world=token(G.TheWorld),
        reader=token(tween_reader()),status=q(950) or 0,requested=q(954)==1,
        saved=q(962),batches=q(961)}
    now.requested=r3_ready(now.status) and now.requested
    if state~="active" or not now.world or not now.reader or not r3_installed or
        not now.requested or now.status~=3 then return now end
    now.interpolated_frames=G.rawget(stats,"interpolated_frames")
    now.tweened_elements=G.rawget(stats,"tweened_elements")
    local keys={"interpolated_frames","tweened_elements","saved","batches"}
    for _,name in G.ipairs(keys) do
        if not valid_counter(now[name]) then return now end
    end
    now.complete=true
    if G.type(previous)~="table" or G.rawget(previous,"complete")~=true or
        G.rawget(previous,"world")~=now.world or G.rawget(previous,"reader")~=now.reader then return now end
    for _,name in G.ipairs(keys) do
        local old=G.rawget(previous,name)
        if not valid_counter(old) or now[name]<=old then return now end
    end
    now.joint_active=true
    return now
end
G.rawset(G,"FrameLabTweenSample",tween_sample)
G.rawset(G,"FrameLabRenderStats",render_stats)
G.rawset(G,"FrameLabRenderControl",r3_control)
local function compatibility()
    local status=q(950) or 0
    local ready=r3_ready(status)
    return {version="1.12.0", native_build=build, game_build=game_build, native=q(0)==1, feature_mask=q(14), physics_mode=q(58), skipped_steps=q(7), disabled_mask=disabled_mask, fallback_count=retries, last_rejection=last_rejection, flags=code, restart_required=pending~="", restart_options=pending, animation_tween=tween, animation_tween_api=tween_reader()~=nil, standalone=standalone,
        wildrender=wild,wildrender_source=wild_source,wildrender_dll=wild_loaded(),
        wildrender_configured=compat.wild==true,wildrender_seen_enabled=wild_seen,render_deferred=guarded,render_owner_changed=changed_owner,
        game_managed_allocations=guarded,fast_queries=q(926) or 0,stock_query_fallbacks=q(927) or 0,
        render_owner=guarded and "wildrender" or (late and "restart-required" or (ready and "r3" or "default")),
        r3_selected=r3_selected,r3_installed=r3_installed,r3_startup_selected=r3_at_start,r3_status=status,r3_ready=ready,r3_requested=ready and q(954)==1,
        draw_unavailable=flagged(2), shader_unavailable=flagged(4), bloom_unavailable=flagged(8),
        local_proxy=flagged(16), duplicate=compat.duplicate==true, legacy_animation=compat.legacy==true,
        loading_peer=compat.loading_peer==true,jump_deferred=compat.jump_deferred==true,
        starvejit_companion=compat.sj==true, loading_companion=compat.installer==true}
end
G.rawset(G,"FrameLabCompatibility",compatibility)
local jit_status=require("jit").status
local fmt = G.string.format
print(fmt("[FrameLab] profile=%d state=%d client=%d runtime=%d jit=%s features=%d sites=%d physics_mode=%d v=1.12.0 mod=1",
    game_build,q(0),q(16),q(36),G.tostring(jit_status()),q(14),q(15),q(58)))
if q(0) ~= 1 then return end
-- Hook only the stock world callbacks. The mod must remain usable if
-- a different game build, package reader or script wrapper hides them.
local function save_status()
    local get=G.rawget(G,"FrameLabSaveStatus")
    if G.type(get)=="function" then
        local ok,result=G.pcall(get)
        if ok and G.type(result)=="table" then return result end
    end
    return {state="unavailable",mode=compat.save_mode}
end
-- BEGIN CPU SPLIT. The default path does not subscribe to any events or poll.
local cpu_state="off"
local stop_cpu,resume_cpu
local function install_cpu_split()
    local client=ctx.is_client==true
    local getter=G.rawget(owner,"GetModConfigData")
    if G.type(getter)~="function" then return end
    local ok,option=G.pcall(getter,"CpuSplit",client)
    if not ok or option~=1 then return end
    local names={
        [0]="idle",[1]="waiting",[2]="active",[-1]="unsupported",[-2]="restricted",
        [-3]="external",[-4]="system_error",[-5]="busy",[-6]="unavailable",[-7]="restore_failed",
    }
    local function state(n)
        local nextstate=names[n] or "unavailable"
        if nextstate~=cpu_state then
            cpu_state=nextstate
            print("[FrameLab] cpu_split="..nextstate)
        end
    end
    if G.type(AddSimPostInit)~="function" or q(942)~=1 then state(-6) return end
    local active
    local function release(s)
        if not s or active~=s then return end
        active=nil
        state(q(941))
        if s.task then s.task:Cancel() s.task=nil end
    end
    stop_cpu=function(world)
        if active and active.world==world then
            local s=active
            release(s)
            return s
        end
    end
    local function poll(s)
        if active~=s or G.rawget(G,"TheWorld")~=s.world then release(s) return end
        local net=G.rawget(G,"TheNet")
        local session=net and net:GetSessionIdentifier()
        if G.type(session)~="string" or #session<8 or #session>128 then return q(941) end
        if client then
            local p=G.rawget(G,"ThePlayer")
            if s.awake and p and p:IsValid() and G.type(p.userid)=="string" and #p.userid>0 then
                return q(940,session,p.userid)
            end
        else
            local all=G.rawget(G,"AllPlayers")
            if all and #all>0 and #all<=128 then
                local users={}
                for _,p in G.ipairs(all) do
                    if p:IsValid() and G.type(p.userid)=="string" and #p.userid>0 then
                        users[#users+1]=p.userid
                    end
                end
                if #users>0 then return q(940,session,G.unpack(users)) end
            end
        end
        return q(941)
    end
    local function tick(s)
        if active~=s then return end
        local success,n=G.pcall(poll,s)
        if active~=s then return end
        if not success or G.type(n)~="number" or n<0 then
            release(s)
            if cpu_state~="restore_failed" then state(success and n or -6) end
        else
            state(n)
        end
    end
    -- Reuse the same event listeners after an aborted migration. A retired
    -- timer can still run once, so check the active owner in tick().
    local function schedule(s)
        active=s
        s.task=s.world:DoStaticPeriodicTask(1,function() tick(s) end,0)
    end
    resume_cpu=function(s)
        if s and not active and not s.removed and s.world==G.TheWorld then schedule(s) end
    end
    state(0)
    AddSimPostInit(function()
        local w=G.rawget(G,"TheWorld")
        if active and active.world==w then return end
        release(active)
        if not w or (client and w.ismastersim) or (not client and not w.ismastersim) then return end
        if G.type(w.DoStaticPeriodicTask)~="function" or G.type(w.ListenForEvent)~="function" then state(-6) return end
        local s={world=w,awake=true}
        w:ListenForEvent("onremove",function() s.removed=true release(s) end)
        if client then
            w:ListenForEvent("playeractivated",function(_,p)
                if active==s and p==G.rawget(G,"ThePlayer") then s.awake=true tick(s) end
            end)
            w:ListenForEvent("playerdeactivated",function(_,p)
                if active==s and (not G.rawget(G,"ThePlayer") or p==G.rawget(G,"ThePlayer")) then
                    s.awake=false
                    state(q(941))
                end
            end)
        else
            w:ListenForEvent("ms_playerleft",function()
                if active==s then tick(s) end
            end)
        end
        schedule(s)
    end)
end
install_cpu_split()
if cpu_state=="off" then print("[FrameLab] cpu_split=off") end
-- END CPU SPLIT
-- Mesh R2 is independent of the game's own animation resource option.
-- Read the local camera, never write to camera, physics or bloom settings.
local mesh_option,mesh_world,mesh_task,mesh_active=0,nil,nil,false
local mesh_listener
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
    if mesh_listener~=w then
        mesh_listener=w
        w:ListenForEvent("onremove",function()
            if mesh_listener==w then mesh_listener=nil end
            if mesh_world==w then
                mesh_world=nil
                mesh_task=nil
                mesh_active=false
                q(740)
            end
        end)
    end
    mesh_task=w:DoPeriodicTask(.25,mesh_tick,0)
end
q(740)
local read_mesh=G.rawget(owner,"GetModConfigData")
if not wild and not tween and not r3_selected and not r3_at_start and q(749)==3 and G.type(read_mesh)=="function" then
    local ok,value=G.pcall(read_mesh,"SceneryMesh",true)
    if ok and (value==1 or value==2) then mesh_option=value end
end
if mesh_option>0 then
    if G.type(AddSimPostInit)=="function" then AddSimPostInit(mesh_install) end
    if G.type(AddPlayerPostInit)=="function" then AddPlayerPostInit(mesh_install) end
end
G.print(fmt("[FrameLab] render=%s render_paths=%d mesh_option=%d",wild and "WildRender" or r3_ready() and "R3" or (q(749)==3 and "R2" or (q(749)==1 and "R1" or "stock")),q(749),mesh_option))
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

-- Use one source for the full observation window, never R2/R3 layer counts.
-- q(935) counts forwarded AnimRender calls when DrawAnimFrame is off limits.
local stop_bloom,resume_bloom
local function setup_high_view()
    if wild then return end
    local getter = G.rawget(owner, "GetModConfigData")
    if G.type(getter) ~= "function" or G.type(AddSimPostInit) ~= "function" then return end
    local ok, mode = G.pcall(getter, "HighViewBloom", true)
    if not ok or (mode ~= 1 and mode ~= 2) then return end
    if q(16) ~= 1 or q(36) ~= 1 or q(48) ~= 1 then return end
    local route=q(933)
    if route==-1 then
        notice("没有可用的动画负载计数，高空泛光保持原样。No render counter for adaptive bloom.")
        return
    end
    local draw_key=route==1 and 935 or 75

    local threshold = mode == 2 and 90 or 55
    local installed, current, listener
    local enabled = true
    local function effect()
        local effects = G.rawget(G, "PostProcessorEffects")
        return G.type(effects) == "table" and effects.Bloom or nil
    end
    local function release(s)
        local hold = s.held
        if not hold then return end
        -- Never write to a replacement postprocessor, a recycled slot, or
        -- a pass the player switched off in Options while the camera was high.
        local pp = G.rawget(G, "PostProcessor")
        if pp == hold.pp and effect() == hold.id and pp:IsBloomEnabled() == true then
            pp:EnablePostProcessEffect(hold.id, true)
            s.changes = s.changes + 1
        end
        s.held = nil
    end
    local function reset(s)
        s.start, s.next_check, s.frames, s.light, s.busy = nil, 0, 0, 0, 0
        s.hz, s.draws, s.steady, s.reference = 0, 0, nil, nil
        release(s)
    end
    local function stop(s)
        if not s or s ~= current then return end
        current = nil
        -- Restore before removing listeners, even during entity teardown.
        if not G.pcall(reset, s) then
            G.print("[FrameLab OB] 图形接口已不可用，请检查游戏泛光选项。")
        end
        s.inst:StopWallUpdatingComponent(s)
        s.inst:RemoveEventCallback("playerdeactivated", s.stop)
        s.inst:RemoveEventCallback("onremove", s.stop)
    end
    stop_bloom = function(world)
        if current and current.world == world then stop(current) end
        if installed == world then installed = nil end
    end
    local function disable(s)
        enabled = false
        stop(s)
        G.print("[FrameLab OB] 图形接口异常，已停止本次高空调节。")
    end
    local function update(s, t)
        local p = s.inst
        if p ~= G.ThePlayer or s.world ~= G.TheWorld or not p:IsValid() then
            stop(s)
            return
        end
        local cam, fe, pp = G.TheCamera, G.TheFrontEnd, G.rawget(G, "PostProcessor")
        local d = cam and cam.distance
        s.distance = G.type(d) == "number" and d or 0
        local id = effect()
        if not p.HUD or not fe or fe:GetActiveScreen() ~= p.HUD
            or (p.HUD.IsMapScreenOpen and p.HUD:IsMapScreenOpen())
            or not (s.distance >= (s.held and 56 or 65) and s.distance < G.math.huge)
            or not pp or G.type(id) ~= "number" or not (id >= 0 and id < G.math.huge)
            or G.type(pp.EnablePostProcessEffect) ~= "function"
            or G.type(pp.IsBloomEnabled) ~= "function" or pp:IsBloomEnabled() ~= true
            or (s.held and (s.held.pp ~= pp or s.held.id ~= id)) then
            reset(s)
            s.next_check = t + 150
            return
        end
        s.next_check = t + 150
        if s.held then
            s.held.peak = G.math.max(s.held.peak, s.distance)
            if s.distance <= .74 * s.held.peak then
                reset(s)
                return
            end
        else
            if not s.reference or G.math.abs(s.distance - s.reference) > 8 then
                s.reference, s.steady = s.distance, t
                s.start, s.busy = nil, 0
            end
            if t - s.steady < 1700 then return end
        end
        if not s.start then
            s.start, s.before, s.frames, s.light, s.busy = t, q(draw_key), 0, 0, 0
            return
        end
        local elapsed = t - s.start
        if elapsed > 1400 or elapsed < 0 then reset(s) return end
        if elapsed < 580 then return end
        local now, count = q(draw_key), s.frames
        s.hz = count * 1000 / elapsed
        s.draws = (now - s.before) / G.math.max(1, count)
        s.start, s.before, s.frames = t, now, 0
        if count < 5 or s.draws < 0 then
            reset(s)
        elseif s.held then
            -- A successful bypass improves the rate and also removes some
            -- draws. Require sustained low scene load before restoring here.
            s.light = s.draws < 640 and s.light + 1 or 0
            if s.light >= 5 then reset(s) end
        else
            s.busy = (s.draws >= 1800 and s.hz < threshold) and s.busy + 1 or 0
            if s.busy < 2 then return end
            -- Touch only the transient post-process pass. The game's
            -- preference, its profile and the settings UI stay untouched.
            s.held = {pp=pp, id=id, peak=s.distance}
            pp:EnablePostProcessEffect(id, false)
            s.changes = s.changes + 1
        end
    end
    local function wall(s)
        if s ~= current or not enabled then return end
        local t = q(1)
        if t < s.last then
            if not G.pcall(reset, s) then disable(s) return end
        end
        s.last = t
        s.frames = s.frames + 1
        if t >= s.next_check and not G.pcall(update, s, t) then disable(s) end
    end
    local function attach(world, p)
        if not p or world ~= installed or world ~= G.TheWorld or p ~= G.ThePlayer or not p:IsValid()
            or (current and current.inst == p and current.world == world) then return end
        stop(current)
        local s = {inst=p, world=world, OnWallUpdate=wall, frames=0, next_check=0,
                   last=0, changes=0, light=0, busy=0}
        s.stop = function() stop(s) end
        current = s
        p:ListenForEvent("playerdeactivated", s.stop)
        p:ListenForEvent("onremove", s.stop)
        p:StartWallUpdatingComponent(s)
    end
    resume_bloom=function()
        local world = G.TheWorld
        if world == installed then return end
        stop(current)
        installed = nil
        if not world or world.ismastersim then return end
        installed = world
        if listener~=world then
            listener=world
            world:ListenForEvent("playeractivated", attach)
            world:ListenForEvent("onremove", function()
                if listener==world then listener=nil end
                if installed == world then
                    installed = nil
                    stop(current)
                end
            end)
        end
        if G.ThePlayer then attach(world, G.ThePlayer) end
    end
    AddSimPostInit(resume_bloom)
    local function describe()
        local s = current
        return {
            mode = mode, threshold = threshold, enabled = enabled,
            source = draw_key==935 and "AnimRender" or "DrawAnimFrame",
            attached = s ~= nil, held = s ~= nil and s.held ~= nil,
            distance = s and s.distance or 0, wall_hz = s and s.hz or 0,
            anim_draws = s and s.draws or 0, changes = s and s.changes or 0,
        }
    end
    local function control(value)
        if G.type(value) == "boolean" and value ~= enabled then
            enabled = value
            if current and not G.pcall(reset, current) then disable(current) end
        end
        local s = describe()
        G.print(fmt("[FrameLab OB] active=%s player=%s bloom_paused=%s distance=%.1f wall_hz=%.1f draws=%.0f changes=%d target_hz=%d source=%s",
            G.tostring(enabled), G.tostring(s.attached), G.tostring(s.held),
            s.distance, s.wall_hz, s.anim_draws, s.changes, s.threshold, s.source))
        return s
    end
    if G.rawget(G, "c_framelab_ob") == nil then G.rawset(G, "c_framelab_ob", control) end
    return describe, control, mode
end
local bloom_info, bloom_control, bloom_mode = setup_high_view()
G.print(fmt("[FrameLab] high_view_bloom=%d", bloom_mode or 0))

local function snapshot()
    local out={compatibility=compatibility(),saves=save_status(),loading=loading_status,tick=G.TheSim:GetTick(),jit=jit_status(),trace_cache=trace_cache,cpu_split=cpu_state}
    out.r3=render_stats()
    out.same_frame_packets=q(931)
    out.high_view_bloom=bloom_mode or 0
    if bloom_info then out.bloom=bloom_info() end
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
    restart_notice()
    render_notice()
    print("[FrameLab] version=1.12.0 native_build="..G.tostring(build).." compat="..G.tostring(code))
    print("[FrameLab] cpu_split="..cpu_state)
    local saves=G.rawget(G,"c_framelab_save")
    if G.type(saves)=="function" then G.pcall(saves) end
    mesh_status()
    if tween or tween_reader() then print("[FrameLab] animation_tween="..tween_status()) end
    if compat.loading_peer then
        print("[FrameLab] dst_fastloading=detected jump_deferred="..G.tostring(compat.jump_deferred==true))
        if compat.jump_deferred and loading_status:find("jump=1",1,true) then
            notice("已有跳转入口仍在运行。请完整退出游戏并重启，刷新两套加载设置。")
        end
    end
    if wild then
        print(fmt("[FrameLab] WildRender fast_queries=%.0f stock_query_fallbacks=%.0f direct=%.0f physics_mode=%d skipped=%.0f",q(926),q(927),q(40),q(58),q(7)))
    end
    local v=render_stats()
    print(fmt("[FrameLab] R3 selected=%s startup=%s installed=%s requested=%s status=%d restart_required=%s",
        G.tostring(v.selected),G.tostring(v.startup_selected),G.tostring(v.installed),
        G.tostring(v.requested),v.status,G.tostring(v.restart_required)))
    print(fmt("[FrameLab] R2 hits=%.0f evicted=%.0f idle=%.0f invalidated=%.0f full=%.0f",
        v.mesh_hits,v.mesh_evicted,v.mesh_idle,v.mesh_invalid,v.mesh_full))
    if v.selected then
        print(fmt("[FrameLab] R3 status=%d tween_detected=%s input=%.0f batches=%.0f saved=%.0f alpha=%.0f skin=%.0f bloom=%.0f multi_texture=%.0f multi_material=%.0f",
            v.status,G.tostring(v.tween),v.input,v.batches,v.saved,v.transparent,v.skinned,v.bloom,v.multi_texture,v.multi_material))
        print(fmt("[FrameLab] R3 cache=%.1f KiB hits=%.0f misses=%.0f fallback=%.0f errors=%.0f frame_p50=%.2fms frame_p95=%.2fms",
            v.cache_bytes/1024,v.hits,v.misses,v.replayed,v.failures,v.p50_us/1000,v.p95_us/1000))
    end
    if bloom_control then bloom_control() end
    memory_report()
    local s=snapshot()
    if prev and s.tick>=prev.tick then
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
    print(fmt("[FrameLab] client=1 VM=%d jit=%s tag_index=%d trace_cache=%s mode=%d methods=%.0f/%.0f GUID_errors=%.0f v=1.12.0 mod=1",
        s[36],G.tostring(s.jit),s[61],G.tostring(s.trace_cache),s[58],s[59],s[42],s[47]))
    print(fmt("[FrameLab] batch_mode=%d builds=%d registrations=%d fallback=%d",
        s.batch_mode,s.batch_files,s.batch_registered,s.batch_skipped))
    prev=s
end
-- Optional, bounded measurement of wall-update intervals, never a GPU-present counter.
-- Attach only during the sampling window. Avoid per-frame diagnostic work otherwise.
local sampling
local function stop_sample(cmp)
    if not cmp or cmp.stopped then return end
    cmp.stopped=true
    if sampling==cmp then sampling=nil end
    local player=cmp.player
    if cmp.removed then player:RemoveEventCallback("onremove",cmp.removed) end
    player:StopWallUpdatingComponent(cmp)
end
local function sample(seconds)
    local player=G.ThePlayer
    if not player or not player:IsValid() or not player.HUD or not G.TheWorld or G.TheWorld.ismastersim then
        print("[FrameLab] 进入世界后再启动本地采样。")
        return
    end
    if sampling and sampling.player==player then print("[FrameLab] 本地采样正在运行。") return end
    seconds=G.tonumber(seconds) or 10
    if not (seconds>=2 and seconds<=60) then print("[FrameLab] 采样时长为 2 到 60 秒。") return end
    stop_sample(sampling)
    local data={}
    local cmp={player=player,seconds=seconds}
    sampling=cmp
    local start,prev_ms
    local n,slow=0,0
    function cmp:OnWallUpdate(dt)
        if cmp.stopped then return end
        local now=q(1)
        if player~=G.ThePlayer or not player:IsValid() or sampling~=cmp then
            return stop_sample(cmp)
        end
        if not start then start=now prev_ms=now return end
        local ms=now-prev_ms
        prev_ms=now
        n=n+1
        data[n]=ms
        if ms>50 then slow=slow+1 end
        if now-start>=seconds*1000 or n>=65536 then
            stop_sample(cmp)
            G.table.sort(data)
            print(fmt("[FrameLab] WallUpdate n=%d sec=%.3f client_hz=%.2f p99_ms=%.2f max_ms=%.2f gt50=%d",
                n,(now-start)/1000,1000*n/G.math.max(now-start,.0001),data[G.math.ceil(n*.99)],data[n],slow))
        end
    end
    if G.type(player.ListenForEvent)=="function" and G.type(player.RemoveEventCallback)=="function" then
        cmp.removed=function() stop_sample(cmp) end
        player:ListenForEvent("onremove",cmp.removed)
    end
    player:StartWallUpdatingComponent(cmp)
    print(fmt("[FrameLab] 开始 %.1f 秒客户端更新采样。",seconds))
end
G.rawset(G,"FrameLabSnapshot",snapshot)
G.rawset(G,"c_framelab",report)
G.rawset(G,"c_framelab_sample",sample)

-- FastJump can be installed later than this mod's entry, at the end of main.
-- Drop world-owned work before retirement. AddSimPostInit will attach it to the
-- next world. VM-wide JIT options and prefab wrappers stay installed once.
if fast_jump then
    local bound,retired
    local function discard()
        local row=retired
        retired=nil
        if row and row.removed then row.world:RemoveEventCallback("onremove",row.removed) end
        return row
    end
    local function leave(world)
        if not world or world~=G.TheWorld or world.ismastersim or (retired and retired.world==world) then return end
        discard()
        local row={world=world,player=G.ThePlayer,sample=sampling and sampling.seconds,
            mesh=mesh_world==world,r3=r3_world==world}
        retired=row
        if G.type(world.ListenForEvent)=="function" and G.type(world.RemoveEventCallback)=="function" then
            row.removed=function() if retired==row then retired=nil end end
            world:ListenForEvent("onremove",row.removed)
        end
        prev=nil
        stop_sample(sampling)
        r3_leave(world,true)
        if stop_bloom then stop_bloom(world) end
        if stop_cpu then row.cpu=stop_cpu(world) end
        if mesh_world==world then
            local task=mesh_task
            mesh_world,mesh_task,mesh_active=nil,nil,false
            q(740)
            if task then task:Cancel() end
        end
    end
    local function entered()
        discard()
        prev=nil
        r3_attach()
    end
    local function rollback()
        prev=nil
        local row=discard()
        if not row then
            if not r3_world and r3_ready() then q(949) end
            return
        end
        local world=row.world
        if world~=G.TheWorld or world.ismastersim or G.type(world.IsValid)~="function"
            or not world:IsValid() then
            if row.r3 and not r3_world then q(949) end
            return
        end
        if row.r3 then r3_attach() end
        if row.mesh then mesh_install() end
        if resume_cpu then resume_cpu(row.cpu) end
        if resume_bloom then resume_bloom() end
        -- Start a fresh window. Never mix measurements across a leave.
        if row.sample and not sampling and row.player==G.ThePlayer and row.player
            and row.player:IsValid() and row.player.HUD then sample(row.sample) end
    end
    local function bind_jump()
        local api=G.rawget(G,"DSTFastJump")
        if G.type(api)~="table" or G.type(api.Register)~="function" then return false end
        if bound==api then return true end
        local ok,registered=G.pcall(api.Register,"framelab.windows.client",{
            BeforeLeave=leave,AfterEnter=entered,Fallback=rollback,
        })
        if ok and registered then bound=api return true end
        return false
    end
    if not bind_jump() and G.type(AddSimPostInit)=="function" then AddSimPostInit(bind_jump) end
end
end
