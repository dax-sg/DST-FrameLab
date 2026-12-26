static int fl_start_spatial(int flags,int client) {
    (void)client;
    (void)flags;
    if (flags&FL_SPATIAL) {
        int sh=0,fe=0;
        sj_srv_install_opt7_8_spatial(&sh,&fe);
        if (!sh || !fe) return -26;
        if ((flags&FL_CACHE) && sj_srv_install_opt26_fe_v5()!=4) return -27;
    }
    return 1;
}
