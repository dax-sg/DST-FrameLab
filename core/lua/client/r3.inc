-- The rendering thread honours activation at the next present boundary.
-- The R3 controller never touches DrawAnimFrame or drives the tween clock.
local r3_selected=compat.r3==true
local r3_at_start=build==11500 and q(934)==1
local r3_installed=build==11500 and q(953)==1
local r3_changed=build==11500 and (r3_selected~=r3_at_start or (compat.r3_mask==true)~=(q(944)==1))
if r3_changed then
    pending=pending=="" and "R3Batch" or pending..",R3Batch"
    if r3_installed and not r3_selected then q(949) end
end
if wild and r3_installed and not r3_changed then q(949) end
restart_notice()
local r3_allowed=not wild and r3_selected and r3_installed and not r3_changed
-- A renderer can arrive after our Lua entry. Reconcile on control, status
-- and world boundaries only, never in the draw loop. A process restart is
-- still required to exchange hooks installed by the first VM.
local function check_renderer()
    local live=wild_loaded()
    if live and not wild then
        wild,late,changed_owner,wild_source,r3_allowed=true,true,true,"dll",false
        pending=pending=="" and "WildRender" or pending..",WildRender"
        if r3_installed then q(949) end
        if q(743)==1 then q(741) end
        render_notice()
        restart_notice()
    end
    return live
end
local function r3_ready(status)
    return r3_allowed and (status or q(950) or 0)>0
end
-- Only the optional FrameLab registration is protected. Successful
-- callbacks still run in the game's normal event dispatch.
local function unlisten(target,event,fn)
    G.pcall(function() target:RemoveEventCallback(event,fn) end)
end
local function listen(target,event,fn)
    local ok,accepted=G.pcall(function() return target:ListenForEvent(event,fn) end)
    if ok and accepted~=false then return true end
    unlisten(target,event,fn)
    return false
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
    if not wild then check_renderer() end
    local w=G.rawget(G,"TheWorld")
    if not r3_ready() or not w or w.ismastersim or w==r3_world or G.type(w.ListenForEvent)~="function" then return end
    r3_leave()
    r3_world=w
    if tween and not tween_reader() then
        notice("DST动画补帧未提供运行接口，请检查其版本和初始化日志。R3 继续使用游戏提交的动画。")
    end
    if not r3_listener or r3_listener.world~=w then
        local token={world=w}
        r3_listener,r3_paused=token,false
        local function removed()
            if r3_listener~=token then return end
            r3_listener=nil
            r3_leave(w)
        end
        if not listen(w,"onremove",removed) then removed() return end
        if r3_listener~=token then return end
    end
    if r3_world~=w or G.rawget(G,"TheWorld")~=w then r3_leave(w) return end
    q(r3_paused and 952 or 951)
end
local function r3_control(enable)
    if not wild then check_renderer() end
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
local r3_timing={"p99_us","present_mhz","hitches","worst_us","samples","recoveries",
    "recovering","minimized","resumes","gaps","context_changes"}
local function render_stats(checked)
    if not checked and not wild then check_renderer() end
    local status=q(950) or 0
    local ready=r3_ready(status)
    local batch=revision==@REV@ and q(1384)
    if G.type(batch)~="table" then batch=nil end
    local s={gles=q(943) or 0,mask_opt=q(944)==1,selected=r3_selected,installed=r3_installed,startup_selected=r3_at_start,
        restart_required=r3_changed or changed_owner,render_deferred=guarded,wildrender=wild,ready=ready,tween=tween,tween_api=tween_reader()~=nil,
        status=status,requested=ready and ((batch and batch[1]) or q(954))==1,
        mesh_hits=(batch and batch[2]) or q(955) or 0,mesh_evicted=(batch and batch[3]) or q(956) or 0,
        mesh_idle=(batch and batch[4]) or q(957) or 0,mesh_invalid=(batch and batch[5]) or q(958) or 0,
        mesh_full=(batch and batch[6]) or q(959) or 0}
    for i,k in G.ipairs(r3_keys) do s[k]=(batch and batch[6+i]) or q(959+i) or 0 end
    if revision==@REV@ and r3_installed then
        for i,k in G.ipairs(r3_timing) do s[k]=(batch and batch[46+i]) or q(909+i) or 0 end
        if s.samples>0 and s.present_mhz>0 then s.present_fps=s.present_mhz/1000 end
    end
    s.fps_target=compat.fps_target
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
    if not wild then check_renderer() end
    local state,stats=read_tween()
    local now={state=state,joint_active=false,world=token(G.TheWorld),
        reader=token(tween_reader()),status=q(950) or 0,requested=q(954)==1,
        saved=q(962),batches=q(961)}
    now.requested=r3_ready(now.status) and now.requested
    now.activity=wild and "delegated" or (r3_paused and "paused" or "waiting")
    now.epoch=revision==@REV@ and q(915) or 0
    now.resumes=revision==@REV@ and q(918) or 0
    if G.type(stats)=="table" then
        for _,name in G.ipairs({"sprite_swap_matches","frame_geometry_frames"}) do
            local value=G.rawget(stats,name)
            if valid_counter(value) then now[name]=value end
        end
    end
    if state~="active" or not now.world or not now.reader or not r3_installed or
        not now.requested or now.status~=3 then return now end
    now.interpolated_frames=G.rawget(stats,"interpolated_frames")
    now.tweened_elements=G.rawget(stats,"tweened_elements")
    local keys={"interpolated_frames","tweened_elements","saved","batches"}
    for _,name in G.ipairs(keys) do
        if not valid_counter(now[name]) then return now end
    end
    now.complete=true
    now.activity="warming"
    if G.type(previous)~="table" or G.rawget(previous,"complete")~=true or
        G.rawget(previous,"world")~=now.world or G.rawget(previous,"reader")~=now.reader or
        G.rawget(previous,"epoch")~=now.epoch or G.rawget(previous,"resumes")~=now.resumes then return now end
    local grew=true
    for _,name in G.ipairs(keys) do
        local old=G.rawget(previous,name)
        if not valid_counter(old) or now[name]<old then now.activity="reset" return now end
        if now[name]==old then grew=false end
    end
    now.joint_active=grew
    now.activity=grew and "active" or "idle"
    return now
end
G.rawset(G,"FrameLabTweenSample",tween_sample)
G.rawset(G,"FrameLabRenderStats",function() return render_stats() end)
G.rawset(G,"FrameLabRenderControl",r3_control)
