static int fl_start_math(int flags,int client) {
    (void)client;
    (void)flags;
    if (flags&FL_MATH) {
        int mul=0,tr=0;
        sj_srv_install_opt3_mat4(&mul,&tr);
        if (!mul || !tr || !sj_srv_install_opt4_strhash()) return -23;
    }
    return 1;
}
