-- Mesh R2 is independent of the game's own animation resource option.
-- Read the local camera, never write to camera, physics or bloom settings.
local mesh_option,mesh_world,mesh_task,mesh_active=0,nil,nil,false
local mesh_listener
local function mesh_enable(enable)
    if wild then enable=false end
    if mesh_active==enable then return end
    mesh_active=enable
    q(enable and 742 or 741)
end
local function mesh_tick()
    if not mesh_world or G.rawget(G,"TheWorld")~=mesh_world or not G.rawget(G,"ThePlayer") or mesh_world.ismastersim then
        mesh_enable(false)
        return
    end
    local cam=G.rawget(G,"TheCamera")
    local distance=cam and cam.distance
    local min_distance=mesh_option==2 and 76 or 100
    mesh_enable(mesh_option>0 and G.type(distance)=="number" and distance>=min_distance)
end
local function mesh_status()
    G.print(fmt("[FrameLab] mesh_option=%d requested=%d backend_status=%d merged=%.0f saved=%.0f builds=%.0f built_KiB=%.1f",
        mesh_option,q(743),q(744),q(745),q(746)-q(745),q(747),q(748)/1024))
end
-- The ticket is also used by the migration controller's Cancel path.
-- A late callback never observes the next world's task or a rollback.
local function cancel_mesh(ticket)
    local handle=ticket.handle
    ticket.handle=nil
    if handle then G.pcall(function() handle:Cancel() end) end
end
local function watch_mesh(w)
    if mesh_listener and mesh_listener.world==w then return true end
    local listener={world=w}
    local function removed()
        if mesh_listener~=listener then return end
        mesh_listener=nil
        if mesh_world==w then
            local ticket=mesh_task
            mesh_world,mesh_task,mesh_active=nil,nil,false
            q(740)
            if ticket then ticket:Cancel() end
        end
    end
    mesh_listener=listener
    if listen(w,"onremove",removed) then return mesh_listener==listener end
    if mesh_listener==listener then mesh_listener=nil end
    return false
end
local function mesh_install()
    if wild or check_renderer() then return end
    local w=G.rawget(G,"TheWorld")
    if not w or w.ismastersim or mesh_world==w then return end
    local previous,ticket=mesh_task,{Cancel=cancel_mesh}
    mesh_world,mesh_task,mesh_active=w,ticket,false
    if previous then previous:Cancel() end
    if mesh_task~=ticket then return end
    q(740)
    if watch_mesh(w) and mesh_task==ticket and G.rawget(G,"TheWorld")==w then
        local function tick()
            if mesh_task==ticket and ticket.handle then mesh_tick() end
        end
        local ok,handle=G.pcall(function() return w:DoPeriodicTask(.25,tick,0) end)
        if ok and handle then ticket.handle=handle end
        if ticket.handle and mesh_task==ticket and G.rawget(G,"TheWorld")==w then return end
    end
    -- Missing or rejected tasks may be retried by AddPlayerPostInit.
    if mesh_task==ticket then mesh_world,mesh_task=nil,nil end
    ticket:Cancel()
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
