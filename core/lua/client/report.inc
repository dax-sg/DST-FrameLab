local function snapshot(mode)
    if mode=="panel" then
        return {r3=render_stats(),high_view_bloom=bloom_mode or 0,mesh_option=mesh_option,mesh_requested=q(743),
            cpu_split=cpu_state,jit=jit_status(),bloom=bloom_info and bloom_info() or nil}
    end
    local out=counters(79)
    out.compatibility=compatibility()
    out.saves=save_status()
    out.loading=loading_status
    out.tick=G.TheSim:GetTick()
    out.jit=jit_status()
    out.trace_cache=trace_cache
    out.cpu_split=cpu_state
    out.r3=render_stats(true)
    out.same_frame_packets=q(931)
    out.high_view_bloom=bloom_mode or 0
    if bloom_info then out.bloom=bloom_info() end
    out.mesh_option,out.mesh_requested,out.mesh_status=mesh_option,q(743),q(744)
    out.mesh_draws,out.mesh_replaced,out.mesh_builds,out.mesh_bytes=q(745),q(746),q(747),q(748)
    out.batch_mode,out.batch_files=batches.mode,batches.files
    out.batch_registered,out.batch_skipped=batches.registered,batches.skipped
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
    print("[FrameLab] version=1.15.0 native_build="..G.tostring(build).." compat="..G.tostring(code))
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
        print(fmt("[FrameLab] target=%s present=%s n=%d p99=%.2fms hitches=%d gaps=%d recoveries=%d resumes=%d",
            G.tostring(v.fps_target or "-"),G.tostring(v.present_fps or "-"),v.samples or 0,
            (v.p99_us or 0)/1000,v.hitches or 0,v.gaps or 0,v.recoveries or 0,v.resumes or 0))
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
    print(fmt("[FrameLab] client=1 VM=%d jit=%s tag_index=%d trace_cache=%s mode=%d methods=%.0f/%.0f GUID_errors=%.0f v=1.15.0 mod=1",
        s[36],G.tostring(s.jit),s[61],G.tostring(s.trace_cache),s[58],s[59],s[42],s[47]))
    print(fmt("[FrameLab] batch_mode=%d builds=%d registrations=%d fallback=%d",
        s.batch_mode,s.batch_files,s.batch_registered,s.batch_skipped))
    prev=s
end
