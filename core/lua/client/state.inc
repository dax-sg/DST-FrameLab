local function compatibility()
    local live=check_renderer()
    local status=q(950) or 0
    local ready=r3_ready(status)
    return {version="1.15.0", native_build=build,revision=revision, game_build=game_build, native=q(0)==1, feature_mask=q(14), physics_mode=q(58), skipped_steps=q(7), disabled_mask=disabled_mask, fallback_count=retries, last_rejection=last_rejection, flags=code, restart_required=pending~="", restart_options=pending, animation_tween=tween, animation_tween_api=tween_reader()~=nil, standalone=standalone,
        wildrender=wild,wildrender_source=wild_source,wildrender_dll=live,
        wildrender_configured=compat.wild==true,wildrender_seen_enabled=wild_seen,render_deferred=guarded,render_owner_changed=changed_owner,
        game_managed_allocations=guarded,fast_queries=q(926) or 0,stock_query_fallbacks=q(927) or 0,
        render_owner=guarded and "wildrender" or (late and "restart-required" or (ready and "r3" or "default")),
        r3_selected=r3_selected,r3_installed=r3_installed,r3_startup_selected=r3_at_start,r3_status=status,r3_ready=ready,r3_requested=ready and q(954)==1,
        draw_unavailable=flagged(2), shader_unavailable=flagged(4), bloom_unavailable=flagged(8),
        local_proxy=flagged(16), duplicate=compat.duplicate==true, legacy_animation=compat.legacy==true,
        loading_peer=compat.loading_peer==true,jump_deferred=compat.jump_deferred==true,
        starvejit_companion=compat.sj==true, loading_companion=compat.installer==true}
end
