/* Offline verification adapter. Bind only the VM and query endpoint. Never
 * install this test library or call the game's native startup routine. */
#include "../src/framelab.c"
/* A single spatial cell with distinct, exactly representable distances.
 * Reverse encounter order, missing Ents slots and mixed numeric keys force
 * the scan, rank and Lua result paths to do real work. There is no real
 * engine. A separate tie fixture supplies a synthetic ordering callback. */
enum { FIXTURE_N=2053 };
static _Alignas(16) uint8_t entities[FIXTURE_N][0x230],mgr[768],sim[256],sh[128];
static uint32_t ids[FIXTURE_N][5];
static void *ptrs[FIXTURE_N];
static SjMsvcSpatialCell fixture;
static void *fake_sim;
static int lab_find(lua_State *L) {
    if(L->top<=L->base || !tvisnum(L->base))return 0;
    double limit=numV(L->base);
    if(limit<1 || limit>FIXTURE_N)return 0;
    fixture.ents.end=ptrs+(unsigned)limit;
    int status=sj_srv_sim_find_entities_impl(&fake_sim,L,1);
    if(status<0){lua_pushboolean(L,0);return 1;}
    return status;
}
static int lab_lookup(lua_State *L) {
    if(L->top-L->base!=2 || !tvistab(L->base) || !tvistab(L->base+1))return 0;
    GCtab *et=tabV(L->base), *keys=tabV(L->base+1);
    SjSrvFindEntItem in[4096];
    TValue out[4096];
    unsigned count=0;
    for(unsigned i=1;i<keys->asize;i++) {
        cTValue *key=arrayslot(keys,i);
        if(!tvisnum(key) || !(numV(key)>=0 && numV(key)<=4294967295.))break;
        if(count>=4095)return 0;
        in[count++].guid=(uint32_t)numV(key);
    }
    fl_gather_items(et,out,in,count);
    for(unsigned i=0;i<count;i++){
        cTValue *v=sj_lj_tab_getu32_fast(et,in[i].guid);
        if(v ? v->u64!=out[i+1].u64 : !tvisnil(out+i+1)) {
            fprintf(stderr,"GUID mismatch at index %u, id=%u\n",i+1,in[i].guid);
            return 0;
        }
    }
    lua_pushinteger(L,(int)count);return 1;
}
/* For equal distances let the stand-in host choose a different cyclic
 * order on every call. The Lua oracle must observe each new order in full. */
static unsigned tie_calls,tie_frees,tie_errors;
static uint32_t implicit;
static void *ordered[FIXTURE_N];
static void tags_init(SjMsvcTagSet *ts){memset(ts,0,sizeof(*ts));}
static void tags_done(SjMsvcTagSet *ts){(void)ts;}
static uint8_t tags_has(const SjMsvcTagSet *ts,const SjHashedStr *h){
    return ts->count && ts->data[0]==h->hash;
}
static void tags_add(SjMsvcTagSet *ts,const SjHashedStr *h){
    implicit=h->hash;ts->data=&implicit;ts->count=1;
}
static void reserve_order(SjMsvcPtrVec *v,size_t capacity){
    if(capacity<20 || capacity>2048 || capacity>FIXTURE_N)++tie_errors;
    v->begin=v->end=ordered;v->cap=ordered+FIXTURE_N;
}
static void free_order(void *p){
    if(p!=ordered)++tie_errors;
    ++tie_frees;
}
static void host_order(void *em,const float *p,float radius,const SjMsvcTagSet *must,
                       const SjMsvcTagSet *cant,const SjMsvcTagSet *one,SjMsvcPtrVec *out) {
    if(em!=mgr || p[0]!=0 || p[1]!=0 || p[2]!=0 || radius!=8.f || must || one ||
       !cant || cant->count!=1 || *cant->data!=0x321a0c13u || out->begin!=ordered)++tie_errors;
    size_t n=(size_t)(fixture.ents.end-ptrs);
    ++tie_calls;
    for(size_t j=0;j<n;j++)ordered[j]=ptrs[(j+tie_calls)%n];
    out->end=ordered+n;
}
static int lab_equal(lua_State *L){
    if(L->top-L->base!=5 || !tvisnum(L->base))return 0;
    double limit=numV(L->base);
    if(!(limit>=2 && limit<=FIXTURE_N))return 0;
    unsigned n=(unsigned)limit;
    for(unsigned j=0;j<n;j++)*(float *)((uint8_t *)ptrs[j]+0x200)=2.f;
    sj_srv_fe_cell_snap_invalidate();
    unsigned before=tie_calls;
    int result=lab_find(L);
    if(result!=1 || tie_calls!=before+1 || tie_calls!=tie_frees || tie_errors)return 0;
    return result;
}
static void fixture_init(lua_State *L) {
    fake_sim=sim;
    *(void **)(sim+0x78)=mgr;
    *(void **)(mgr+FL_EM_GRID)=sh;
    *(SjMsvcSpatialCell **)(sh+8)=&fixture;
    *(SjMsvcSpatialCell **)(sh+16)=&fixture+1;
    *(float *)(sh+0x38)=8;
    fixture.ents.begin=ptrs;
    const char *names[]={"_combat","character","sleepy","merm","monster"};
    unsigned divs[]={1,3,11,5,7};
    for(unsigned i=0;i<FIXTURE_N;i++) {
        uint8_t *e=entities[i];
        unsigned j=i+1;
        ptrs[FIXTURE_N-j]=e;
        *(uint32_t *)(e+8)=j<=32?j:100000+j;
        *(float *)(e+0x200)=j*(1.f/512.f);
        SjMsvcTagSet *tags=(SjMsvcTagSet *)(e+0x150);
        tags->data=ids[i];tags->count=0;
        for(unsigned k=0;k<5;k++)if(j%divs[k]==0) {
            uint32_t h=sj_srv_string_hash_len(names[k],strlen(names[k]));
            unsigned l=tags->count++;
            while(l && ids[i][l-1]>h){ids[i][l]=ids[i][l-1];--l;}
            ids[i][l]=h;
        }
    }
    fl_tag_index=fl_groups_enabled=g_srv_fe_inval_hooks_ok=1;
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();
    g_srv_ents_key_ref=LUA_NOREF;g_srv_lua_cache_g=G(L);
    lua_pushliteral(L,"Ents");g_srv_ents_key_ref=luaL_ref(L,LUA_REGISTRYINDEX);
    g_srv_tagset_ctor=tags_init;g_srv_tagset_dtor=tags_done;
    g_srv_tagset_has=tags_has;g_srv_tagset_add=tags_add;
    g_srv_vec_reserve=reserve_order;g_srv_klei_free=free_order;g_srv_entmgr_find=host_order;
    tie_calls=tie_frees=tie_errors=0;
    lua_pushcclosure(L,lab_equal,0);lua_setfield(L,LUA_GLOBALSINDEX,"lab_equal");
    lua_pushcclosure(L,lab_find,0);lua_setfield(L,LUA_GLOBALSINDEX,"lab_find");
    lua_pushcclosure(L,lab_lookup,0);lua_setfield(L,LUA_GLOBALSINDEX,"lab_lookup");
}
__declspec(dllexport) int lab_query(HMODULE vm,lua_State *L) {
    if(!fl_resolve_api(vm) || !fl_vm_layout(L))return 0;
    fl_context.vm.owner=L; fl_context.vm.thread=GetCurrentThreadId();fl_context.vm.abi=1;fl_context.process.state=1;
    fl_context.process.flags=FL_LUNA;fl_status_enabled=1;fl_context.process.client=0;
    fixture_init(L);
    lua_pushcclosure(L,fl_mod_query,0);lua_setfield(L,LUA_GLOBALSINDEX,"lab_q");
    return 1;
}
