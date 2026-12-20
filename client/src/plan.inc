/* The plan is complete before any edit becomes visible. All profile-specific
 * addresses come from the upstream table or the fixed simulation call site. */
static int fl_patches;
/* Render changes always form the final, optional suffix of the plan.
   Keep the simulation, RAM loader, animation asset lookups and network
   changes intact. This function only discards unpublished changes. */
static int fl_render_mark;
static size_t fl_render_bytes;
static int fl_yield_render(void) {
    if (fl_wild_resident()) fl_compat|=FL_COMPAT_WILD|FL_COMPAT_WILD_DLL;
    if (!(fl_compat&FL_COMPAT_WILD)) return 0;
    fl_count=fl_patches=fl_render_mark;
    g_srv_island_used=fl_render_bytes;
    if (g_fastanim_tls_idx!=TLS_OUT_OF_INDEXES) {
        TlsFree(g_fastanim_tls_idx);
        g_fastanim_tls_idx=TLS_OUT_OF_INDEXES;
    }
    fl_flags&=~(FL_BLOOM|FL_UNIFORM);
    fl_compat&=~(FL_COMPAT_DRAW|FL_COMPAT_SHADER|FL_COMPAT_BLOOM);
    fl_render_fast=fl_batch_allowed=fl_scene_pose=mx_watching=r3_installed=0;
    if (r3_selected) r3_status(-2);
    return 1;
}
static int fl_plan_all(int flags) {
    fl_compat&=~(FL_COMPAT_DRAW|FL_COMPAT_SHADER|FL_COMPAT_BLOOM);
    if (g_srv_rvas && g_srv_rvas->is_client && fl_wild_resident())
        fl_compat|=FL_COMPAT_WILD|FL_COMPAT_WILD_DLL;
    fl_flags=flags;
    fl_scene_pose=0;
    if (flags<0 || (flags&~FL_ALL) || ((flags&64) && !(flags&1)) ||
        ((flags&32) && !(flags&16)) || ((flags&FL_DIRECT) && !(flags&FL_LUNA))) return -5;
    int client=g_srv_rvas->is_client;
    if (flags&FL_LUNA) {
        if (!fl_tables()) return -9;
        sj_srv_init_luna_tables();
    }
    if (!fl_prepare_meter()) return -10;
    fl_pacing=(flags&512)!=0;
    if (!fl_prepare_timing()) return -19;
    fl_cap=(flags&256)?(fl_physics_mode?fl_physics_mode:1):0;
    int adj=0,defer=0,deser=0,sub=0,slab=0;
    sj_srv_install_opt1_bullet((flags&FL_SLAB)!=0,&adj,&defer,&deser,&sub,&slab);
    if ((flags&1) && !adj) return -11;
    if ((flags&FL_DEFER) && !defer) return -20;
    if ((flags&FL_DESER) && !deser) return -21;
    if ((flags&FL_SLAB) && !slab) return -22;
    if ((flags&2) && sj_srv_install_opt17_bt_step_fast()!=4) return -12;
    if ((flags&4) && sj_srv_install_opt18_bt_integ_fast()!=3) return -13;
    if ((flags&8) && sj_srv_install_opt19_phys_setshape_fast()!=2) return -14;
    if ((flags&16) && sj_srv_install_opt20_bt_phys_w5()!=((flags&32)?3:2)) return -15;
    if ((flags&64) && sj_srv_install_opt21_phys_mask_inplace()!=3) return -16;
    if ((flags&128) && !sj_srv_install_opt22_bt_sync_motion()) return -17;
    if (flags&FL_MATH) {
        int mul=0,tr=0;
        sj_srv_install_opt3_mat4(&mul,&tr);
        if (!mul || !tr || !sj_srv_install_opt4_strhash()) return -23;
    }
    if (flags&FL_ENT) {
        int upd=0,wall=0;
        if (!sj_srv_install_opt5_postupdate() || !sj_srv_install_opt6_get_entity()) return -24;
        sj_srv_install_opt15_em_updates(&upd,&wall);
        if (!upd || !wall) return -25;
    }
    if (flags&FL_SPATIAL) {
        int sh=0,fe=0;
        sj_srv_install_opt7_8_spatial(&sh,&fe);
        if (!sh || !fe) return -26;
        if ((flags&FL_CACHE) && sj_srv_install_opt26_fe_v5()!=4) return -27;
    }
    if ((flags&FL_LUNA) && sj_srv_install_opt9_luna_thunks()!=SJ_SRV_LUNA_NCLASSES) return -28;
    if (flags&FL_DIRECT) {
        if (!sj_srv_verify_direct_bridge()) return -29;
        if (!sj_srv_install_phys_update_active()) return -45;
        fl_direct_count=fl_map_direct();
    }
    if ((flags&FL_ZIP) && !sj_srv_install_opt11_loadlua()) return -30;
    if (flags&FL_ANIM) {
        int build=0,anim=0;
        sj_srv_install_opt12_anim_cache(&build,&anim);
        if (!build || !anim) return -31;
    }
    if ((flags&FL_PROXY) && sj_srv_install_opt13_proxies()!=9) return -32;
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
    if (client) {
        LARGE_INTEGER frequency;
        if (!QueryPerformanceFrequency(&frequency)) return -37;
        g_opt_exe_base=g_srv_base;
        g_opt_log=g_srv_log;
        g_qpc_freq=frequency.QuadPart;
        if ((flags&(FL_FIFO|FL_VIS)) && !sj_srv_install_client_clock()) return -38;
        if (flags&FL_FIFO) {
            int deferred=0;
            g_client_net_budget_ms=fl_net_budget>0?fl_net_budget:5.;
            if (!sj_install_opt3_net_pacing(&deferred) || !deferred) return -39;
            sj_dst_opt_win64_server_set_sim_gc_cb(sj_client_on_sim_update_gc);
        }
        fl_render_mark=fl_count;
        fl_render_bytes=g_srv_island_used;
        if (fl_yield_render()) return 1;
        /* Roll back only unpublished entries from the optional group.
           Foreign render owners are never unhooked or overwritten. */
        if (flags&FL_BLOOM) {
            int mark=fl_count;
            size_t used=g_srv_island_used;
            if (!sj_install_opt7_bloom_cull()) {
                fl_count=mark;
                g_srv_island_used=used;
                fl_flags&=~FL_BLOOM;
                fl_compat|=FL_COMPAT_BLOOM;
            }
        }
        if (flags&FL_UNIFORM) {
            int mark=fl_count,bones=0;
            size_t used=g_srv_island_used;
            if (!sj_install_opt8_uniform_cache(&bones)) {
                fl_count=mark;
                g_srv_island_used=used;
                fl_flags&=~FL_UNIFORM;
                fl_compat|=FL_COMPAT_SHADER;
                fl_batch_allowed=0;
            } else if (!bones) {
                if (!r3_selected && !(fl_compat&FL_COMPAT_TWEEN)) fl_compat|=FL_COMPAT_DRAW;
                fl_batch_allowed=0;
            } else if (fl_render_fast && (flags&FL_MATH)) {
                fl_scene_pose=fl_prepare_scenery();
            }
        }
        if (!(fl_flags&(FL_BLOOM|FL_UNIFORM))) fl_render_fast=0;
#if defined(FL_LOCAL_MOD) && !defined(FL_UNIT)
        if (r3_selected || fl_scene_pose) r3_install_graphics();
#endif
    }
    fl_patches=fl_count;
    return 1;
}

#include "../../profiles/plan_retry.inc"
