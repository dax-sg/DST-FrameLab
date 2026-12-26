static int fl_start_methods(int flags,int client) {
    (void)client;
    (void)flags;
    if ((flags&FL_LUNA) && sj_srv_install_opt9_luna_thunks()!=SJ_SRV_LUNA_NCLASSES) return -28;
    if (flags&FL_DIRECT) {
        if (!sj_srv_verify_direct_bridge()) return -29;
        if (!sj_srv_install_phys_update_active()) return -45;
        fl_direct_count=fl_map_direct();
    }
    return 1;
}
