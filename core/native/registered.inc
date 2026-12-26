/* Observe successful registrations at the existing, validated Luna dispatch.
 * A single plain required string is unambiguous. Unseen or reused IDs, mixed
 * tag sets, nonstandard arguments and other VM owners use the engine path. */
static int fl_observe_registration(void *obj,lua_State *L,sj_luna_mfunc_fn original) {
    const void *sim=*(void *const *)obj;
    const global_State *g=G(L);
    uint32_t tag=0;
    int plain=L->top==L->base+1 && tvistab(L->base) &&
              tabV(L->base)->asize>=2 && tvisnil(arrayslot(tabV(L->base),0)) &&
              sj_srv_fe_parse_tag_tv(L->base,&tag,1)==1 && tag!=0;
    int rc=original(obj,L);
    if(rc==1 && L->top>L->base && tvisnum(L->top-1)) {
        double id=numV(L->top-1);
        if(id>=0 && id<FL_REG_SLOTS && (unsigned)id==id) {
            FlRegKey *k=&fl_space.registry[(unsigned)id];
            if(!plain || !sim || (k->state && (k->g!=g || k->sim!=sim || k->tag!=tag)))k->state=-1;
            else if(!k->state)*k=(FlRegKey){g,sim,tag,1};
        }
    }
    return rc;
}
static int fl_try_registered_empty(void *obj,lua_State *L) {
    TValue *b=L->base;
    if(L->top!=b+6 || !tvisnum(b+5) || !g_srv_fe_inval_hooks_ok ||
       g_srv_lua_cache_g!=G(L))return 0;
    double id=numV(b+5);
    if(!(id>=0 && id<FL_REG_SLOTS && (unsigned)id==id))return 0;
    const FlRegKey *k=fl_space.registry+(unsigned)id;
    const uint8_t *sim=*(const uint8_t *const *)obj;
    if(k->state!=1 || !sim || k->sim!=sim || k->g!=G(L))return 0;
    for(int i=1;i<=4;i++) if(!tvisnum(b+i) || !isfinite(numV(b+i)) || fabs(numV(b+i))>1.e6)return 0;
    const uint8_t *em=*(const uint8_t *const *)(sim+0x78);
    if(!em || !sj_current_plain_ents(L,g_srv_ents_key_ref))return 0;
    const uint8_t *sh=*(const uint8_t *const *)(em+FL_EM_GRID);
    if(!sh)return 0;
    ++fl_empty_test;
    if(!fl_no_required_tag(*(const SjMsvcSpatialCell *const *)(sh+8),
                           *(const SjMsvcSpatialCell *const *)(sh+16),
                           *(const float *)(sh+0x38),(float)numV(b+1),(float)numV(b+3),
                           (float)numV(b+4),k->tag))return 0;
    lua_createtable(L,0,0);
    ++fl_empty_hit;
    return 1;
}
