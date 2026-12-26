static int fl_start_archive(int flags,int client) {
    (void)client;
    (void)flags;
    if ((flags&FL_ZIP) && !sj_srv_install_opt11_loadlua()) return -30;
    return 1;
}
