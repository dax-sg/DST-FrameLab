static int fl_start_proxy(int flags,int client) {
    (void)client;
    (void)flags;
    if ((flags&FL_PROXY) && sj_srv_install_opt13_proxies()!=9) return -32;
    return 1;
}
