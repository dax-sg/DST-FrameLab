#if FL_ROLE_CLIENT
/* Process-lifetime evidence from the mod roster, independent of a resident DLL. */
static int fl_wild_seen_enabled;
#endif
static double fl_query(int32_t key) {
    if(key>=FLM_BASE) {
        if(key>FLM_QUERY_MAX)return -1;
        if(key==1380)return fl_page_count;
        if(key==1387)return (double)fl_space.repeat.learned;
        if(key==1388)return (double)fl_space.repeat.hits;
        if(key==1389)return (double)fl_space.repeat.changed;
        if(key==1390)return (double)fl_space.repeat.disagree;
        if(key==1391)return (double)fl_space.repeat.limits;
        if(key==1392)return (double)fl_space.repeat.expired;
#ifdef FL_V8_LINK
        extern double fl_loader_metric(int);
        if(key>=FLM_LOAD_BASE)return fl_loader_metric(key-FLM_LOAD_BASE);
#endif
        return fl_module_read(&fl_modules,key,fl_ms_per_count);
    }
    if (key==930) return fl_context.process.compat;
    if (key==936) return FL_GAME_BUILD;
    if (key==937) return fl_disabled_mask;
    if (key==938) return fl_retry_count;
    if (key==939) return fl_last_rejection;
#if FL_ROLE_CLIENT
#include "../../client/src/query.inc"
#else
#include "../../server/src/query.inc"
#endif
    switch(key) {
        case 0: return fl_context.process.state;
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
        case 14: return fl_context.process.flags;
        case 15: return fl_count;
        case 16: return fl_context.process.client;
        case 36: return fl_context.vm.abi;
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
#if FL_ROLE_CLIENT
        case 68: return fl_context.process.render_fast;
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
#else
#if defined(FL_LOCAL_MOD) || defined(FL_UNIT)
        case 68:return fl_tree_calls;
        case 69:return fl_tree_hits;
        case 70:return fl_tree_nodes;
        case 71:return fl_tree_writes;
        case 90:return fl_ai_food;
        case 91:return fl_ai_threat;
        case 92:return fl_ai_skipped_food;
        case 93:return fl_ai_skipped_threat;
        case 94:return fl_ai_guard;
        case 95:return fl_ai_end;
        case 96:return fl_ai_tail;
        case 97:return fl_ai_visible;
        case 98:return fl_rosters;
        case 99:return fl_roster_candidates;
        case 100:return fl_roster_active;
        case 101:return fl_roster_fallback;
        case 102:return fl_filter_enabled;
        case 103:return fl_roster_enabled;
        case 104:return fl_order_hints;
        case 105:return fl_brain_hints;
#endif
        case 72:return fl_tt_calls;
        case 73:return fl_tt_pairs;
        case 74:return fl_tt_slow;
        case 75:return fl_status_enabled;
        case 76:return fl_pairs_enabled;
        case 77:return fl_group_uses;
        case 78:return fl_candidates;
        case 79:return fl_not_selected;
        case 80:return fl_groups_enabled;
        case 81:return fl_motion_joined;
        case 82:return fl_motion_reused;
        case 83:return fl_xyz_cells;
        case 84:return fl_xyz_items;
        case 85:return fl_xyz_retagged;
        case 86:return fl_intersections;
        case 87:return fl_choices;
        case 88:return fl_dense_scan;
        case 89:return fl_order_native;
#endif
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
