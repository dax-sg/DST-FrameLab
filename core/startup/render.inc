#if FL_ROLE_CLIENT
#include "../../client/src/render_plan.inc"
#else
static int fl_start_render(int flags,int client) {
    (void)client;
    if ((flags&FL_BLOOM) && !sj_install_opt7_bloom_cull()) return -40;
    if (flags&FL_UNIFORM) {
        int bones=0;
        if (!sj_install_opt8_uniform_cache(&bones) || !bones) return -41;
    }
    return 1;
}
#endif
