#if !defined(FL_V8_LINK) && !LJ_HASGCARENA
#include "validate.c"
#include "repeat.c"
#endif
/* Only the same native game tick and the same ordinary globals may
 * reuse a previously observed tie order. Non-DST render owners stay out. */
static int fl_rank_key(FlRepeatKey *out,const void *sim,const void *em,const uint8_t *sh,
                       float x,float y,float z,float r,float cell,uint32_t shape,
                       const uint32_t *m,unsigned nm,const uint32_t *c,unsigned nc,
                       const uint32_t *a,unsigned na) {
    if(nm>4 || nc>4 || na>4 || !g_srv_fe_inval_hooks_ok ||
       !fl_space.owner || (fl_context.process.compat&FL_COMPAT_WILD) ||
       !(cell>=1 && r<=3.f*cell))return 0;
    memset(out,0,sizeof(*out));
    out->grid=(uintptr_t)sh;out->manager=(uintptr_t)em;
    /* The same simulation clock fields as the fixed-update observer. */
    uint32_t t,u;
    memcpy(&t,(const uint8_t*)sim+0x90,4);memcpy(&u,(const uint8_t*)sim+0xa0,4);
    out->frame=((uint64_t)t<<32)|u;
    out->generation=fl_space.generation;out->epoch=fl_space.epoch;
    out->x=x;out->y=y;out->z=z;out->r=r;out->cell=cell;out->shape=shape;
    out->nm=nm;out->nc=nc;out->no=na;
    if(nm)memcpy(out->tags,m,nm*4u);
    if(nc)memcpy(out->tags+4,c,nc*4u);
    if(na)memcpy(out->tags+8,a,na*4u);
    return 1;
}

/* Avoid following a long hash chain for a repeated GUID when the current
 * table itself proves the slot. Numeric key AND live value are checked.
 * A resize, table replacement, nil/dead key or unrelated hint always falls
 * back to the same ordinary lookup. The output and hints are disjoint. */
static inline void fl_gather_ordered(const GCtab *et,TValue *arr,
                                    const uint32_t *ids,size_t n) {
    const uint32_t asize=et->asize,mask=et->hmask;
    const TValue *array=tvref(et->array);
    const Node *nodes=noderef(et->node);
    uint32_t *hint=fl_space.repeat.hint;
    for(size_t i=0;i<n;++i) {
        const uint32_t id=ids[i];
        if(id<asize){arr[i+1].u64=array[id].u64;continue;}
        if(!id){
            cTValue *v=sj_lj_tab_getu32_fast(et,id);
            if(v)arr[i+1].u64=v->u64;else setnilV(arr+i+1);
            continue;
        }
        TValue key;key.n=(lua_Number)id;
        const Node *p=nodes+(hint[i]&mask);
        if(p->key.u64!=key.u64 || tvisnil(&p->val)){
            p=hashnum(et,&key);
            while(p && p->key.u64!=key.u64)p=nextnode(p);
            if(!p){setnilV(arr+i+1);continue;}
            hint[i]=(uint32_t)(p-nodes);
        }
        arr[i+1].u64=p->val.u64;
    }
}

/* Always allocate a fresh Lua result and gather from the caller's live
 * Ents. IDs reside on the calling stack, never in reusable storage during
 * an allocation, a GC finalizer, or a metamethod. */
static void fl_push_ordered_live(lua_State *L,const uint32_t *ids,size_t n,uint32_t max_id) {
    lua_getfield(L,LUA_GLOBALSINDEX,"Ents");
    int idx=lua_gettop(L);
    lua_createtable(L,(int)n,0);
    GCtab *out_t=tabV(L->top-1);
    if(tvistab(L->top-2) && !tabref(tabV(L->top-2)->metatable) &&
       out_t->asize>n && !fl_requires_barrier(G(L),obj2gco(out_t))) {
        const GCtab *et=tabV(L->top-2);
        TValue *arr=tvref(out_t->array);
        if(n>=FL_REPLAY_MIN && n<=FL_REPLAY_MAX && fl_space.repeat.ready==2) {
            /* max_id is copied with this exact list before allocation.
               Resolve the array AFTER any finalizer, using the live asize.
               No Lua value, node or array pointer survives the call. */
            if(max_id<et->asize){
                const TValue *array=tvref(et->array);
                for(size_t i=0;i<n;++i)arr[i+1].u64=array[ids[i]].u64;
            }else fl_gather_ordered(et,arr,ids,n);
        } else {
#if FL_ROLE_CLIENT
        for(size_t i=0;i<n;i++) {
            cTValue *v=sj_lj_tab_getu32_fast(et,ids[i]);
            if(v)arr[i+1].u64=v->u64;else setnilV(arr+i+1);
        }
#else
        for(size_t i=0;i<n;i++)fl_read_guid(et,arr+i+1,ids[i]);
#endif
        }
    } else {
        for(size_t i=0;i<n;i++) {
            lua_rawgeti(L,idx,(int)ids[i]);
            lua_rawseti(L,-2,(int)(i+1));
        }
    }
    lua_remove(L,idx);
}
static void fl_push_ordered(lua_State *L,const uint32_t *ids,size_t n) {
    fl_push_ordered_live(L,ids,n,UINT32_MAX);
}
static __attribute__((noinline)) int fl_try_ordered(lua_State *L,int arg_base,
        const FlRepeatKey *key,const SjMsvcSpatialCell *begin,const SjMsvcSpatialCell *end) {
    uint32_t ids[FL_REPLAY_MAX];
    if(!sj_current_plain_ents(L,g_srv_ents_key_ref))return 0;
    size_t n=fl_repeat_match(&fl_space.repeat,key,begin,end,ids);
    if(!n)return 0;
    fl_push_ordered_live(L,ids,n,fl_space.repeat.max_id);
    if(arg_base){L->base[0]=L->top[-1];L->top=L->base+1;}
#if FL_ROLE_CLIENT
    ++fl_find_fast_results;
#endif
    return 1;
}
