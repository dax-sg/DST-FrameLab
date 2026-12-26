static int fl_start_entities(int flags,int client) {
    (void)client;
    (void)flags;
    if (flags&FL_ENT) {
        int upd=0,wall=0;
        if (!sj_srv_install_opt5_postupdate() || !sj_srv_install_opt6_get_entity()) return -24;
        sj_srv_install_opt15_em_updates(&upd,&wall);
        if (!upd || !wall) return -25;
    }
    return 1;
}
