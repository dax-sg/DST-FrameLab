static int fl_start_physics(int flags,int client) {
    (void)client;
    (void)flags;
    int adj=0,defer=0,deser=0,sub=0,slab=0;
    sj_srv_install_opt1_bullet((flags&FL_SLAB)!=0,&adj,&defer,&deser,&sub,&slab);
    if ((flags&1) && !adj) return -11;
#if !FL_ROLE_CLIENT
    if (!client && (flags&1) && fl_pairs_enabled && !fl_prepare_tree_pairs()) return -73;
#endif
    if ((flags&FL_DEFER) && !defer) return -20;
    if ((flags&FL_DESER) && !deser) return -21;
    if ((flags&FL_SLAB) && !slab) return -22;
    if ((flags&2) && sj_srv_install_opt17_bt_step_fast()!=4) return -12;
    if ((flags&4) && sj_srv_install_opt18_bt_integ_fast()!=3) return -13;
    if ((flags&8) && sj_srv_install_opt19_phys_setshape_fast()!=2) return -14;
    if ((flags&16) && sj_srv_install_opt20_bt_phys_w5()!=((flags&32)?3:2)) return -15;
    if ((flags&64) && sj_srv_install_opt21_phys_mask_inplace()!=3) return -16;
    if ((flags&128) && !sj_srv_install_opt22_bt_sync_motion()) return -17;
    return 1;
}
