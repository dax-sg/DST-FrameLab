static int fl_start_replication(int flags,int client) {
    (void)client;
    (void)flags;
    if (flags&FL_NET) {
        int clean=0,ser=0,post=0,tags=0,bsw=0;
        sj_srv_install_opt14_rm3(1,1,&clean,&ser,&post,&tags,&bsw);
        if (!clean || !ser || !post || !tags || bsw!=4) return -33;
        if (!sj_srv_install_opt31_rm3_preser(clean)) return -34;
    }
    if ((flags&FL_NV) && !sj_srv_install_opt16_nv_fast()) return -35;
    if (flags&FL_VIS) {
        int mask=0,vis=0;
        sj_srv_install_opt23_rm3_vismask(1,client,&mask,&vis);
        if (!mask || (client && !vis)) return -36;
    }
    return 1;
}
