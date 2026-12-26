    if (key==929) return fl_wild_seen_enabled;
    if(key==943)return __atomic_load_n(&r3_api_level,__ATOMIC_ACQUIRE);
    if(key==944)return r3_mask_opt;
    if(key==949){r3_leave_world();return 0;}
    if((key>=950&&key<1000)||(key>=910&&key<=920))return r3_query(key);
    if (key==926) return (double)fl_find_fast_results;
    if (key==927) return (double)fl_find_stock_results;
    if (key==928) return fl_wild_resident();
    if (key==932) return 11500;
    /* Keep q(75) in DrawAnimFrame units for existing diagnostics. When the
       tween or R3 owns that path, use forwarded AnimRender calls, after
       culling and before layer expansion. Never count R3 submissions here. */
    if (key==933) {
        if ((fl_context.process.flags&FL_UNIFORM) && g_orig_draw_anim_frame &&
            !r3_selected && !(fl_context.process.compat&(FL_COMPAT_TWEEN|FL_COMPAT_DRAW))) return 0;
        return (fl_context.process.flags&FL_BLOOM) ? 1 : -1;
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
            case 749: return (fl_context.process.client && fl_context.process.render_fast && (fl_context.process.flags&FL_UNIFORM)?1:0) + 2*fl_scene_pose;
            case 740:
                __atomic_store_n(&mx_enabled,0,__ATOMIC_RELEASE);
                __atomic_add_fetch(&mx_epoch,1,__ATOMIC_RELEASE);
                return 0;
            case 741:
                __atomic_store_n(&mx_enabled,0,__ATOMIC_RELEASE);
                return 0;
            case 742:
#if defined(FL_LOCAL_MOD) && !defined(FL_UNIT)
                if(!mx_watching||r3_selected||(fl_context.process.compat&FL_COMPAT_WILD)||fl_wild_resident())return 0;
#endif
                if(!fl_context.process.client||!fl_scene_pose||!fl_context.process.render_fast||fl_context.process.state!=1)return 0;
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
