/* Offline comparison utility, compiled once per source tree. Not part of
 * the mod. Each implementation sees the same Lua VM, fixtures and inputs. */
#define FL_UNIT 1
#include "framelab.c"
#define LAB __declspec(dllexport)
enum { NLAB=1023 };
static _Alignas(16) uint8_t entity[NLAB][0x240],transform[NLAB][0x200];
static _Alignas(16) uint8_t manager[768],worldsim[256],grid[128],sentinel[80],links[NLAB][80];
static uint32_t tags[NLAB][32],key[24];
static void *members[NLAB];
static _Alignas(16) uint8_t children[4][0x230];
static void *subs[4]={children[0],children[1],children[2],children[3]};
static SjMsvcSpatialCell cell;
static SjSrvFindEntItem input[2048],buffer[2048];
static SjWin64EngineRvas config;
static volatile uint64_t callback_sum;
static uint32_t rng;
static unsigned roll(void) {
    rng=rng*1664525u+1013904223u;
    return rng>>8;
}
static void movement_fallback(void *a,void *b,const float *p) {
    (void)a;(void)b;(void)p;callback_sum++;
}
static void manager_fallback(void *a,void *b,const float *p,const float *q) {
    (void)a;(void)b;(void)p;(void)q;callback_sum+=10;
}
static void position_fallback(void *a,const float *p) {
    (void)a;(void)p;callback_sum+=100;
}
static void *make_map(int lo,int hi){
    if(lo>=hi)return sentinel;
    int m=(lo+hi)/2;
    void **ptr=(void **)links[m];
    ptr[0]=make_map(lo,m);
    ptr[2]=make_map(m+1,hi);
    ptr[3]=entity[m];
    return ptr;
}
static SjSrvBtHashedCache pair_cache;
static void *vt[2];
static _Alignas(16) uint8_t pair_policy[16],bp[280];
static FlBoundsNode tree[512];
static int used;
static FlBoundsNode *build_tree(unsigned n,int axis){
    FlBoundsNode *q=&tree[used++];
    q->hi[0]=q->hi[1]=q->hi[2]=8.f;
    if(n==1) {
        q->left=(void*)entity[used];
        if(axis>=0){
            q->lo[0]=axis*.25f;
            q->hi[0]=q->lo[0]+1.f;
        }
    }else {
        q->left=build_tree(n/2,axis);
        q->right=build_tree(n-n/2,axis<0?-1:axis+(int)n/2);
        q->lo[0]=q->left->lo[0];
        q->hi[0]=q->right->hi[0];
    }
    return q;
}
enum { DENSE_COUNT=160*159/2 };
static SjSrvBtPair host_pairs[DENSE_COUNT];
static unsigned next_pair;
static SjSrvBtPair *append_pair(void *cache,void *a,void *b){
    SjSrvBtHashedCache *c=cache;
    if(c->m_size>=DENSE_COUNT)abort();
    SjSrvBtPair *p=c->m_data+c->m_size++;
    p->p0=a;p->p1=b;
    return p;
}
static SjSrvBtPair *existing_pair(void *cache,void *a,void *b){
    SjSrvBtHashedCache *c=cache;
    SjSrvBtPair *p=c->m_data+next_pair++;
    if(p->p0!=a || p->p1!=b)abort();
    return p;
}
static SjSrvBtPair *record_pair(void *cache,void *a,void *b) {
    (void)cache;
    callback_sum+=*(uint32_t *)((uint8_t *)a+8)+31u * *(uint32_t *)((uint8_t *)b+8);
    return NULL;
}
/* Full Lua->FindEntities->Lua. All squared distances are unique multiples
 * of 1/1024 below 512, well clear of the unavailable host tie path. */
static SjMsvcSpatialCell cells16[16];
static uint8_t dist_used[524289];
static void *test_sim;
static void setup_cells(void){
    const char *names[]={"_combat","character","monster","merm","sleepy","_health",
                         "animal","player","worker","wall","structure","tree"};
    uint32_t ids[12];
    for(unsigned i=0;i<12;i++)ids[i]=sj_srv_string_hash_len(names[i],strlen(names[i]));
    test_sim=worldsim;
    *(SjMsvcSpatialCell **)(grid+8)=cells16;
    *(SjMsvcSpatialCell **)(grid+16)=cells16+16;
    memset(dist_used,0,sizeof(dist_used));
    for(int g=0;g<16;g++){
        SjMsvcSpatialCell *c=cells16+g;
        c->cx=g/4-2;c->cz=g%4-2;
        c->ents.begin=members+48*g;c->ents.end=c->ents.begin+48;
        for(int j=0;j<48;j++){
            int i=g*48+j,x,z,r2;
            do {
                x=c->cx*256+1+(int)(roll()%255u);
                z=c->cz*256+1+(int)(roll()%255u);
                r2=x*x+z*z;
            }while(dist_used[r2]);
            dist_used[r2]=1;
            float *xyz=(float *)(entity[i]+0x200);
            xyz[0]=x*(1.f/32);xyz[1]=0;xyz[2]=z*(1.f/32);
            SjMsvcTagSet *t=(SjMsvcTagSet *)(entity[i]+0x150);
            t->count=0;
            const unsigned freq[]={80,23,21,12,9,82,41,3,11,20,37,18};
            for(unsigned m=0;m<12;m++)if(roll()%100<freq[m]){
                uint32_t id=ids[m];unsigned idx=t->count++;
                while(idx && t->data[idx-1]>id){t->data[idx]=t->data[idx-1];--idx;}
                t->data[idx]=id;
            }
        }
    }
}
static int lab_find16(lua_State *L){
    unsigned j=(unsigned)numV(L->base);
    if(j && j%3u==0) {
        /* Swap two positions in the same cell. Notify both changes. */
        unsigned i=(j*17u)%768u;
        float *p=(float *)(entity[i]+0x200),*q=(float *)(entity[i^1u]+0x200);
        sj_srv_fe_on_pos_change(p[0],p[2],q[0],q[2],8.f);
        sj_srv_fe_on_pos_change(q[0],q[2],p[0],p[2],8.f);
        float tmp[3];
        memcpy(tmp,p,sizeof(tmp));memcpy(p,q,sizeof(tmp));memcpy(q,tmp,sizeof(tmp));
    }
    if(sj_srv_sim_find_entities_impl(&test_sim,L,1)!=1)lua_pushnil(L);
    return 1;
}
LAB void prepare(unsigned which,unsigned seed) {
    rng=seed;callback_sum=0;
    g_srv_base=0;g_srv_rvas=&config;
    config.spatial.em_upd_ent_pos=(uintptr_t)sj_srv_em_update_ent_pos_hook;
    g_srv_orig_em_upd_pos=manager_fallback;
    g_srv_orig_sh_upd_pos=movement_fallback;
#if defined(LAB144)
    static FlChange site;
    site.address=(uint8_t*)sj_srv_em_update_ent_pos_hook;site.length=FL_EM_ENTRY_SIZE;
    memcpy(site.after,site.address,FL_EM_ENTRY_SIZE);
    fl_em_site=&site;
#endif
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();fl_groups_enabled=fl_tag_index=1;
    *(void **)(worldsim+0x78)=manager;
    *(void **)(manager+FL_EM_GRID)=grid;
    *(void **)(grid+0x28)=sentinel;
    *(float *)(grid+0x38)=fl_space.last_size=8.f;
    sentinel[0x29]=1; *(void **)(sentinel+8)=make_map(0,NLAB);
    cell.ents.begin=members;cell.ents.end=members+512;
    for(unsigned j=0;j<24;j++)key[j]=311+151*j;
    for(unsigned i=0;i<NLAB;i++){
        uint8_t *e=entity[i],*tr=transform[i];
        members[i]=e;
        *(void***)(e+0x88)=subs;*(void***)(e+0x90)=subs+(which==21?4:0);
        *(unsigned *)(e+8)=i+10001;
        *(int32_t *)(e+0x18)=(int32_t)i+1;
        *(void **)(e+0xf0)=worldsim;
        *(void **)(e+0x1f0)=tr+0x20;e[0x1c9]=1;
        memset(tr,0,0x200);
        for(unsigned j=0;j<16;j+=5) {
            ((float *)(tr+0x90))[j]=1.f;
            ((float *)(tr+0xd0))[j]=1.f;
        }
        float *p=(float *)(e+0x200);
        p[0]=(roll()&2047)*(1.f/256);p[1]=(roll()&255)*(1.f/256);p[2]=(roll()&2047)*(1.f/256);
        SjMsvcTagSet *t=(SjMsvcTagSet *)(e+0x150);
        t->data=tags[i];t->count=0;
        if(i%4)t->data[t->count++]=key[0];
        if(i%23==0)t->data[t->count++]=key[1];
        if(i%17==0)t->data[t->count++]=key[2];
        if(i%51==0)t->data[t->count++]=key[3];
        for(int j=4;j<24;j++)if(roll()%4)t->data[t->count++]=key[j];
    }
    if(which==23 || which==24)setup_cells();
    if(which==16) {
        SjMsvcTagSet *t=(SjMsvcTagSet*)(entity[1]+0x150);
        t->data[0]=sj_srv_string_hash_len("_combat",7);
        t->data[1]=sj_srv_string_hash_len("character",9);
    }
    for(unsigned i=0;i<2048;i++)input[i]=(SjSrvFindEntItem){(roll()+1)*.00002f,i};
    if(which==27){
        for(unsigned i=0;i<2048;i+=47)input[i].dist2=0.f;
    }else if(which==28){
        for(unsigned i=0;i<2048;i++)input[i].dist2=4.f;
    }else if(which==29){
        for(unsigned i=0;i<2048;i++)input[i].dist2=(i%2u)?input[i].dist2*.00001f:input[i].dist2*1024.f;
    }
    used=0;memset(tree,0,sizeof(tree));build_tree(160,which==12?0:-1);
    *(void **)pair_policy=bp; *(void **)(bp+0xe0)=&pair_cache;*(uint32_t *)(bp+0xfc)=0;
    vt[1]=(void*)sj_srv_bt_add_hook;pair_cache.vtable=vt;
    sj_srv_bt_free_sidecar(&pair_cache);
    pair_cache.m_data=host_pairs;pair_cache.m_size=0;
    pair_cache.m_capacity=which==25 || which==26?DENSE_COUNT:0;
    g_srv_orig_bt_add=record_pair;
    if(which==25 || which==26){
        g_srv_orig_bt_add=append_pair;
        fl_tt_walk(tree,tree,tree,pair_policy);
        if(pair_cache.m_size!=DENSE_COUNT)abort();
        if(which==25)g_srv_orig_bt_add=existing_pair;
        *(uint32_t *)(bp+0xfc)=0;
    }
}
static __attribute__((noinline)) size_t find_lab(unsigned type,unsigned i){
    unsigned a=0,b=0;
    /* Synthetic mixed query set. Same distribution over every 100 requests.
     * Exercise 12 unfiltered, 50 single, 18 double, 18 OR, and 2 mixed
     * requests. Split the multi-tag cases into sparse and common tags. */
    int mixed=type==22;
    if(mixed){
        unsigned k=(i*37u)%100u;
        type=k<12?0:k<62?2:k<71?3:k<80?19:k<88?4:k<98?20:5;
    }
    if(mixed?(i%3u==0):(type==1 || type==4)) {
        float *p=(float *)(entity[(i*13u)&511]+0x200);
        float x=((i*997u)&1023u)*(1.f/128);
        sj_srv_fe_on_pos_change(p[0],p[2],x,p[2],8.f);p[0]=x;
    }
    if(type==2)a=1;
    if(type==19)a=2;
    if(type==20)b=2;
    if(type==3)a=2;
    if(type==4)b=2;
    if(type==5){a=1;b=2;}
    return sj_srv_fe_scan_cells_raw(&cell,&cell+1,8,4.f,0,4.f,3.f+(i&15)*.15f,
              type==19?key+4:key,a,key+3,1,type==20?key+4:key+1,b,buffer,2048);
}
LAB uint64_t run_lab(unsigned type,unsigned rounds){
    uint64_t sum=0;
    if(type<6 || type==19 || type==20 || type==22){
        for(unsigned j=0;j<rounds;j++){
            size_t n=find_lab(type,j);sum+=n+(n?buffer[n/2].guid:0);
        }
    }else if(type==6 || type==21){
        for(unsigned i=0;i<rounds;i++) {
            unsigned j=(i*17u)%NLAB;
            float p[3]={(i&1023u)*.0075f,0.f,((i*37u)&1023u)*.0075f};
            sj_srv_bt_sync_setpos_fast(transform[j],entity[j],p,position_fallback);
        }
        for(unsigned j=0;j<NLAB;j++)sum+=*(uint32_t *)(entity[j]+0x200);
    }else if((type>=7 && type<=10) || (type>=27 && type<=29)){
        size_t amounts[]={32,112,512,1800};
        size_t n=type>=27?1800:amounts[type-7];
        for(unsigned i=0;i<rounds;i++){
            memcpy(buffer,input+(i&127),n*sizeof(*buffer));
            sj_srv_find_ent_radix_sort(buffer,n);
            sum+=fl_needs_game_order(buffer,n)+buffer[n/2].guid;
        }
    }else if(type==25 || type==26) {
        for(unsigned i=0;i<rounds;i++) {
            next_pair=0;
            if(type==26)pair_cache.m_size=0;
            fl_tt_walk(tree,tree,tree,pair_policy);
            if((type==25 && next_pair!=DENSE_COUNT) || pair_cache.m_size!=DENSE_COUNT)abort();
        }
        sum+=*(uint32_t *)(bp+0xfc);
    }else if(type==11 || type==12){
        for(unsigned i=0;i<rounds;i++)fl_tt_walk(tree,tree,tree,pair_policy);
        sum+=*(uint32_t *)(bp+0xfc);
    }
    return sum+callback_sum;
}
static int lab_save(lua_State *L) {
    lua_pushboolean(L,fl_tree_save(L));
    return 1;
}
static int lab_tag(lua_State *L){
    static void *proxy[4];proxy[0]=entity[1];
    int n=fl_try_direct(L,SJ_WIN64_LUNA_ENTITY,0,proxy);
    if(n!=1){lua_pushnil(L);return 1;}
    return n;
}
static int lab_gather(lua_State *L) {
    const GCtab *et=tabV(L->base);
    const size_t n=512u;
    SjSrvFindEntItem *items=input;
    TValue out[513],*arr=out;
    uint64_t sum=0;
    for(unsigned j=0;j<512;j++) {
        items[j].guid=(uint32_t)numV(L->base+1)+((j*29+11)&511);
    }
#if defined(LAB144)
    fl_gather_items(et,arr,items,n);
#else
                  size_t i;
                  for (i = 0u; i < n; i++) {
                    uint32_t guid = items[i].guid;
                    cTValue *value = sj_lj_tab_getu32_fast(et, guid);
                    if (value)
                      arr[i + 1u].u64 = value->u64;
                    else
                      setnilV(&arr[i + 1u]);
                  }
#endif
    for(unsigned j=1;j<=512;j++)if(tvisnum(arr+j))sum+=(uint32_t)numV(arr+j);
    lua_pushnumber(L,(double)sum);return 1;
}
LAB int attach_lab(HMODULE h,lua_State *L,const char *name) {
#if defined(FL_BRAIN_LIMIT)
    /* Only the status operation is timed here. ai144.py exercises the
     * server-only trigger points absent from this fixture. */
    (void)fl_ai_prefix;
    (void)fl_ai_roster;
    (void)fl_prefetch_brains;
#endif
    if(!fl_resolve_api(h)||!fl_vm_layout(L))return 0;
    fl_context.vm.owner=L;fl_context.vm.thread=GetCurrentThreadId();fl_context.vm.abi=1;fl_context.process.state=1;
    lua_pushcclosure(L,lab_save,0);lua_setfield(L,LUA_GLOBALSINDEX,name);
    char keyname[32];
    snprintf(keyname,sizeof(keyname),"%s_tag",name);
    lua_pushcclosure(L,lab_tag,0);lua_setfield(L,LUA_GLOBALSINDEX,keyname);
    snprintf(keyname,sizeof(keyname),"%s_gather",name);
    lua_pushcclosure(L,lab_gather,0);lua_setfield(L,LUA_GLOBALSINDEX,keyname);
    snprintf(keyname,sizeof(keyname),"%s_find",name);
    lua_pushcclosure(L,lab_find16,0);lua_setfield(L,LUA_GLOBALSINDEX,keyname);
    g_srv_lua_cache_g=G(L);
    lua_pushliteral(L,"Ents");g_srv_ents_key_ref=luaL_ref(L,LUA_REGISTRYINDEX);
    fl_map[SJ_WIN64_LUNA_ENTITY][0]=5;
    return 1;
}
