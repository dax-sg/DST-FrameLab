static int fl_start_clock(int flags,int client) {
    (void)client;
    (void)flags;
    if (flags&FL_LUNA) {
        if (!fl_tables()) return -9;
        sj_srv_init_luna_tables();
    }
    if (!fl_prepare_meter()) return -10;
    fl_pacing=(flags&512)!=0;
    if (!fl_prepare_timing()) return -19;
    fl_cap=(flags&256)?(fl_physics_mode?fl_physics_mode:1):0;
    return 1;
}
