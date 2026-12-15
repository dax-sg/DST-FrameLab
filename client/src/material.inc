/* Single-bind fast path. All positions come from the current draw. On
   an unsupported binding, replay the list with the standard version tests. */
static inline void fl_material_list(const void *shader,uint32_t gl_prog,
         uint8_t *stage,uint8_t *defs_vec,uint8_t *utable,void *render_state,
         const uint8_t *defs_base,const uint8_t *stacks,size_t span) {
    const uint32_t *it=*(const uint32_t *const *)(stage+0x40);
    const uint32_t *end=*(const uint32_t *const *)(stage+0x48);
    for(;it!=end;it++) {
        const uint8_t *def=defs_base+72ull*(*it);
        uint8_t *binding=*(uint8_t *const *)(def+48);
        const uint8_t *last=*(const uint8_t *const *)(def+56);
        if((uintptr_t)last-(uintptr_t)binding!=24){
            if(last==binding)continue;
            goto slow;
        }
        uint32_t hash=*(const uint32_t *)binding;
        const FlSlotHint *hint=fl_hint_for(&fl_render_hints,hash);
        if(hint->key!=fl_hint_key(g_uc_slot_cache.gen,hash) || hint->offset>=span)goto slow;
        const uint8_t *slot=stacks+hint->offset;
        uint32_t depth=*(const uint32_t *)(slot+0x88);
        if(!depth)goto slow;
        const uint8_t *top=slot+8+16ull*(depth-1u);
        uint32_t version=*(const uint32_t *)top,prior=*(uint32_t *)(binding+16);
        if(version==prior)continue;
        int32_t type=*(const int32_t *)def;
        int32_t loc=*(const int32_t *)(binding+20);
        const float *value=*(const float *const *)(top+8);
        int force=prior==0 || prior==UINT32_MAX;
        if(type==20) {
            *(uint32_t *)(binding+16)=version;
            if(!sj_uc_val_check_and_update(&g_uc_val_cache,shader,defs_base,
                   gl_prog,loc,20,value,64,force))
                (*g_iat_glUniformMatrix4fv)(loc,1,0,value);
        } else if(type>=2 && type<=4 && hash!=SJ_FASTANIM_BONES_HASH) {
            const uint8_t *v0=*(const uint8_t *const *)(def+16);
            const uint8_t *v1=*(const uint8_t *const *)(def+24);
            if((uintptr_t)v1-(uintptr_t)v0>=48)goto slow;
            *(uint32_t *)(binding+16)=version;
            if(!sj_uc_val_check_and_update(&g_uc_val_cache,shader,defs_base,
                   gl_prog,loc,(uint16_t)type,value,(size_t)type*4,force)){
                if(type==4)(*g_iat_glUniform4fv)(loc,1,value);
                else if(type==3)(*g_iat_glUniform3fv)(loc,1,value);
                else (*g_iat_glUniform2fv)(loc,1,value);
            }
        } else if(type==0 || type==1) {
            *(uint32_t *)(binding+16)=version;
            if(!sj_uc_val_check_and_update(&g_uc_val_cache,shader,defs_base,
                   gl_prog,loc,(uint16_t)type,value,4,force))
                (*g_iat_glUniform1f)(loc,value[0]);
        } else goto slow;
    }
    return;
slow:
    sj_apply_uniform_list_opt(shader,gl_prog,stage,defs_vec,utable,render_state);
}
static int fl_material_stage(const void *shader,uint32_t gl_prog,uint8_t *stageA,
          uint8_t *stageB,uint8_t *defs_vec,uint8_t *utable,void *render_state) {
    const uint8_t *defs=*(const uint8_t *const *)(defs_vec+8);
    uint32_t nb=*(const uint32_t *)(utable+0x8018);
    const uint8_t *const *buckets=*(const uint8_t *const *const *)(utable+0x8010);
    uint8_t *stacks=*(uint8_t **)(utable+0x8388);
    uint8_t *end=*(uint8_t **)(utable+0x8390);
    if(!defs || !nb || !buckets || !stacks || end<stacks)return 0;
    size_t span=(size_t)(end-stacks);
    if(span%0x90u!=0 || span/0x90u>UINT32_MAX)return 0;
    fl_validate_hints(&fl_render_hints,&g_uc_slot_cache,utable,stacks,buckets,nb,(uint32_t)(span/0x90u));
    fl_material_list(shader,gl_prog,stageA,defs_vec,utable,render_state,defs,stacks,span);
    if(stageB)fl_material_list(shader,gl_prog,stageB,defs_vec,utable,render_state,defs,stacks,span);
    return 1;
}
