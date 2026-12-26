/* A plan only stages entries. On a local mismatch discard every staged
 * entry, then re-plan without that feature and its dependents. Only one
 * completed plan can reach fl_commit. Shared ABI/meter/clock faults remain
 * fatal to native dispatch. Public loading and Lua save parsing are separate. */
static unsigned fl_disabled_mask,fl_retry_count;
static int fl_last_rejection;
static int fl_plan_resilient(int flags) {
    const int requested=flags;
    memset(&fl_modules,0,sizeof(fl_modules));
    fl_last_rejection=0;
    fl_retry_count=fl_disabled_mask=0;
    for (;;) {
        const int state=fl_plan_all(flags);
        if (state==1) {
            fl_disabled_mask=(unsigned)(requested & ~fl_context.process.flags);
            return state;
        }
        int drop=fl_failed_group(state)&flags;
        fl_drop_plan();
        if (flags<0 || fl_retry_count>=29) return state;
#ifdef FL_PLAN_SERVER
        if (state==-73 && fl_pairs_enabled) fl_pairs_enabled=0;
        else
#endif
        if (!drop) return state;
        flags&=~drop;
        fl_last_rejection=state;
        ++fl_retry_count;
        if (g_srv_log) fl_log("profile=" FL_BUILD_TEXT " retry=%u rejected=%d removed=%d",
                              fl_retry_count,state,drop);
        /* Nothing in the discarded patch island may remain active. */
        g_srv_phys_update_active_hooked=0;
        g_srv_direct_verified=0;
        fl_direct_count=0;
        if (!(flags&FL_LUNA)) fl_trace_cache=0;
        if (!(flags&FL_SPATIAL) || !(flags&FL_CACHE)) fl_tag_index=0;
#ifdef FL_PLAN_SERVER
        if (!(flags&FL_DIRECT)) fl_filter_enabled=fl_roster_enabled=0;
        if (!(flags&FL_SPATIAL)) fl_filter_enabled=0;
        if (!(flags&FL_LUNA)) fl_status_enabled=0;
        if (!(flags&1)) fl_pairs_enabled=0;
        if (!fl_tag_index) fl_groups_enabled=0;
#else
        if (!(flags&FL_LUNA)) fl_tag_index=0;
        if (!(flags&FL_ANIM) || !(flags&FL_UNIFORM)) fl_batch_allowed=0;
#endif
    }
}
