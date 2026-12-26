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
        if s.started then G.pcall(function() s.inst:StopWallUpdatingComponent(s) end) end
        unlisten(s.inst,"playerdeactivated",s.stop)
        unlisten(s.inst,"onremove",s.stop)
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
        if not p or world ~= installed or world ~= G.TheWorld or p ~= G.ThePlayer
            or (current and current.inst == p and current.world == world) then return end
        local ok,valid=G.pcall(function() return p:IsValid() end)
        if not ok or not valid then return end
        stop(current)
        local s = {inst=p, world=world, OnWallUpdate=wall, frames=0, next_check=0,
                   last=0, changes=0, light=0, busy=0}
        s.stop = function() stop(s) end
        current = s
        if not listen(p,"playerdeactivated",s.stop) or current~=s or
            not listen(p,"onremove",s.stop) or current~=s then return stop(s) end
        s.started=true
        local ok,accepted=G.pcall(function() return p:StartWallUpdatingComponent(s) end)
        if not ok or accepted==false then stop(s) end
    end
    resume_bloom=function()
        local world = G.TheWorld
        if world == installed then return end
        stop(current)
        installed = nil
        if not world or world.ismastersim then return end
        installed = world
        if not listener or listener.world~=world then
            local token={world=world}
            listener=token
            local function activate(w,p)
                if listener==token then attach(w,p) end
            end
            local function removed()
                if listener~=token then return end
                listener=nil
                if installed==world then
                    installed=nil
                    stop(current)
                end
            end
            if not listen(world,"playeractivated",activate) or listener~=token or
                not listen(world,"onremove",removed) or listener~=token then
                unlisten(world,"playeractivated",activate)
                removed()
                return
            end
        end
        if G.ThePlayer then attach(world, G.ThePlayer) end
    end
    if AddSimPostInit(resume_bloom)==false then return end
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
