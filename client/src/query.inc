/* Process-lifetime evidence from the mod roster, independent of a resident DLL. */
static int fl_wild_seen_enabled;
static double fl_query(int32_t key) {
    if (key==929) return fl_wild_seen_enabled;
    if(key==943)return __atomic_load_n(&r3_api_level,__ATOMIC_ACQUIRE);
    if(key==944)return r3_mask_opt;
    if(key==949){r3_leave_world();return 0;}
    if(key>=950&&key<1000)return r3_query(key);
    if (key==936) return FL_GAME_BUILD;
    if (key==937) return fl_disabled_mask;
    if (key==938) return fl_retry_count;
    if (key==939) return fl_last_rejection;
    if (key==926) return (double)fl_find_fast_results;
    if (key==927) return (double)fl_find_stock_results;
    if (key==928) return fl_wild_resident();
    if (key==930) return fl_compat;
    if (key==932) return 11200;
    /* Keep q(75) in DrawAnimFrame units for existing diagnostics. When the
       tween or R3 owns that path, use forwarded AnimRender calls, after
       culling and before layer expansion. Never count R3 submissions here. */
    if (key==933) {
        if ((fl_flags&FL_UNIFORM) && g_orig_draw_anim_frame &&
            !r3_selected && !(fl_compat&(FL_COMPAT_TWEEN|FL_COMPAT_DRAW))) return 0;
        return (fl_flags&FL_BLOOM) ? 1 : -1;
    }
    if (key==934) return r3_selected;
    if (key==935) {
        const uint64_t skipped=__atomic_load_n(&fl_bloom_skip,__ATOMIC_RELAXED);
        const uint64_t renders=__atomic_load_n(&fl_bloom_draw,__ATOMIC_RELAXED);
        return renders>skipped ? (double)(renders-skipped) : 0.;
    }
    if (key==931) return (double)fl_same_frame_packets;
    if(key>=740 && key<=749){
        switch(key){
            case 749: return (fl_client && fl_render_fast && (fl_flags&FL_UNIFORM)?1:0) + 2*fl_scene_pose;
            case 740:
                __atomic_store_n(&mx_enabled,0,__ATOMIC_RELEASE);
                __atomic_add_fetch(&mx_epoch,1,__ATOMIC_RELEASE);
                return 0;
            case 741:
                __atomic_store_n(&mx_enabled,0,__ATOMIC_RELEASE);
                return 0;
            case 742:
#if defined(FL_LOCAL_MOD) && !defined(FL_UNIT)
                if(!mx_watching||r3_selected||(fl_compat&FL_COMPAT_WILD))return 0;
#endif
                if(!fl_client||!fl_scene_pose||!fl_render_fast||fl_state!=1)return 0;
                __atomic_store_n(&mx_enabled,1,__ATOMIC_RELEASE);
                return 1;
            case 743:return __atomic_load_n(&mx_enabled,__ATOMIC_ACQUIRE);
            case 744:return __atomic_load_n(&mx_state_code,__ATOMIC_RELAXED);
            case 745:return (double)__atomic_load_n(&mx_stats[16],__ATOMIC_RELAXED);
            case 746:return (double)__atomic_load_n(&mx_stats[17],__ATOMIC_RELAXED);
            case 747:return (double)__atomic_load_n(&mx_stats[22],__ATOMIC_RELAXED);
            case 748:return (double)__atomic_load_n(&mx_stats[27],__ATOMIC_RELAXED);
        }
    }
    switch(key) {
        case 0: return fl_state;
        case 1: return fl_now()*fl_ms_per_count;
        case 2: return fl_calls;
        case 3: return fl_phys_counts*fl_ms_per_count;
        case 4: return fl_requested;
        case 5: return fl_executed;
        case 6: return fl_changed;
        case 7: return fl_dropped;
        case 8: return fl_multi;
        case 9: return fl_dt*1000;
        case 10: return fl_max_dt*1000;
        case 11: return fl_over;
        case 12: return fl_fixed60;
        case 13: return fl_fixed30;
        case 14: return fl_flags;
        case 15: return fl_count;
        case 16: return fl_client;
        case 36: return fl_abi;
        case 37: return fl_find_calls;
        case 38: return fl_luna_calls;
        case 39: return fl_luna_hits;
        case 40: return fl_direct_calls;
        case 41: return fl_zip_hits;
        case 42: return fl_direct_count;
        case 43: return g_srv_fe_inval_hooks_ok;
        case 44: return g_srv_pu_ent_driven_ok;
        case 45: return g_srv_spawn_prefab_ok;
        case 46: return fl_created;
        case 47: return fl_create_mismatch;
        case 48: return fl_active_vm();
        case 49: return fl_registered_fast;
        case 50: return fl_relocated_thread;
        case 51: return fl_other_l;
        case 52: return __atomic_load_n(&fl_uniforms,__ATOMIC_RELAXED);
        case 53: return __atomic_load_n(&fl_trimmed,__ATOMIC_RELAXED);
        case 54: return __atomic_load_n(&fl_bloom_draw,__ATOMIC_RELAXED);
        case 55: return __atomic_load_n(&fl_bloom_skip,__ATOMIC_RELAXED);
        case 56: return fl_packets;
        case 57: return fl_serializations;
        case 58: return fl_cap;
        case 60: return fl_trace_cache;
        case 61: return fl_tag_index;
        case 62: return fl_empty_test;
        case 63: return fl_empty_hit;
        case 64: return fl_cell_test;
        case 65: return fl_cell_hit;
        case 66: return fl_filter_candidates;
        case 67: return fl_filter_excluded;
        case 68: return fl_render_fast;
        case 69: return fl_receive_yields;
        case 70: return fl_deferred_yields;
        case 71: return fl_resumed_bodies;
        case 72: return fl_order_native;
        case 73: return fl_batch_allowed;
        case 74: return fl_anim_valid<0 ? 0 : fl_anim_valid;
        case 75: return __atomic_load_n(&fl_anim_draws,__ATOMIC_RELAXED);
        case 76: return __atomic_load_n(&fl_bone_calls,__ATOMIC_RELAXED);
        case 77: return __atomic_load_n(&fl_anim_uniforms,__ATOMIC_RELAXED);
        case 78: return __atomic_load_n(&fl_bone_sent,__ATOMIC_RELAXED);
        case 79: return __atomic_load_n(&fl_bone_requested,__ATOMIC_RELAXED);
        case 80: return fl_verified_animation_files();
        case 59: {
            int seen=0;
            for (unsigned j=1;j<sizeof(fl_method)/sizeof(fl_method[0]);j++)
                if (fl_direct_usage[j]) ++seen;
            return seen;
        }
        default:
            if (key>=1001 && key<=1251) return fl_direct_usage[key-1000];
            return fl_timing_query(key);
    }
}
static __attribute__((unused)) void fl_invoke_query(void *fn,const uint64_t *args,uint64_t *result) {
    int32_t arg;
    memcpy(&arg,args,sizeof(arg));
    double ret=((double(*)(int32_t))fn)(arg);
    memcpy(result,&ret,sizeof(ret));
}



