/* Render changes always form the final, optional suffix of the plan.
   Keep the simulation, RAM loader, animation asset lookups and network
   changes intact. This function only discards unpublished changes. */
static int fl_render_mark;
static size_t fl_render_bytes;
static int fl_yield_render(void) {
    if (fl_wild_resident()) fl_context.process.compat|=FL_COMPAT_WILD|FL_COMPAT_WILD_DLL;
    if (!(fl_context.process.compat&FL_COMPAT_WILD)) return 0;
    fl_count=fl_patches=fl_render_mark;
    g_srv_island_used=fl_render_bytes;
    if (g_fastanim_tls_idx!=TLS_OUT_OF_INDEXES) {
        TlsFree(g_fastanim_tls_idx);
        g_fastanim_tls_idx=TLS_OUT_OF_INDEXES;
    }
    fl_context.process.flags&=~(FL_BLOOM|FL_UNIFORM);
    fl_context.process.compat&=~(FL_COMPAT_DRAW|FL_COMPAT_SHADER|FL_COMPAT_BLOOM);
    fl_context.process.render_fast=fl_batch_allowed=fl_scene_pose=mx_watching=r3_installed=0;
    if (r3_selected) r3_status(-2);
    return 1;
}
static int fl_start_render(int flags,int client) {
    (void)client;
    if (fl_yield_render()) return 1;
    /* Roll back only unpublished entries from the optional group.
       Foreign render owners are never unhooked or overwritten. */
    if (flags&FL_BLOOM) {
        int mark=fl_count;
        size_t used=g_srv_island_used;
        if (!sj_install_opt7_bloom_cull()) {
            fl_count=mark;
            g_srv_island_used=used;
            fl_context.process.flags&=~FL_BLOOM;
            fl_context.process.compat|=FL_COMPAT_BLOOM;
        }
    }
    if (flags&FL_UNIFORM) {
        int mark=fl_count,bones=0;
        size_t used=g_srv_island_used;
        if (!sj_install_opt8_uniform_cache(&bones)) {
            fl_count=mark;
            g_srv_island_used=used;
            fl_context.process.flags&=~FL_UNIFORM;
            fl_context.process.compat|=FL_COMPAT_SHADER;
            fl_batch_allowed=0;
        } else if (!bones) {
            if (!r3_selected && !(fl_context.process.compat&FL_COMPAT_TWEEN)) fl_context.process.compat|=FL_COMPAT_DRAW;
            fl_batch_allowed=0;
        } else if (fl_context.process.render_fast && (flags&FL_MATH)) {
            fl_scene_pose=fl_prepare_scenery();
        }
    }
    if (!(fl_context.process.flags&(FL_BLOOM|FL_UNIFORM))) fl_context.process.render_fast=0;
#if defined(FL_LOCAL_MOD) && !defined(FL_UNIT)
    if (r3_selected || fl_scene_pose) r3_install_graphics();
#endif
    return 1;
}
