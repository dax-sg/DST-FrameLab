static int fl_start_animation(int flags,int client) {
    (void)client;
    (void)flags;
    if (flags&FL_ANIM) {
        int build=0,anim=0;
        sj_srv_install_opt12_anim_cache(&build,&anim);
        if (!build || !anim) return -31;
    }
    return 1;
}
