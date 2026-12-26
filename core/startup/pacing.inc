static int fl_start_pacing(int flags,int client) {
    (void)client;
    (void)flags;
    LARGE_INTEGER frequency;
    if (!QueryPerformanceFrequency(&frequency)) return -37;
    g_opt_exe_base=g_srv_base;
    g_opt_log=g_srv_log;
    g_qpc_freq=frequency.QuadPart;
    if ((flags&(FL_FIFO|FL_VIS)) && !sj_srv_install_client_clock()) return -38;
    if (flags&FL_FIFO) {
        int deferred=0;
        g_client_net_budget_ms=fl_net_budget>0?fl_net_budget:5.;
        if (!sj_install_opt3_net_pacing(&deferred) || !deferred) return -39;
        sj_dst_opt_win64_server_set_sim_gc_cb(sj_client_on_sim_update_gc);
    }

#if FL_ROLE_CLIENT
    fl_render_mark=fl_count;
    fl_render_bytes=g_srv_island_used;
#endif
    return 1;
}
