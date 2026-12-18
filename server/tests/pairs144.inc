/* A small host pair cache with real FrameLab bookkeeping. No physics engine
 * or game process is loaded. Validate successive appends, duplicates, full
 * slots, nested appends and changes to live dispatch during traversal. */
static _Alignas(16) unsigned char px144[48][48];
static SjSrvBtPair pdata144[1024];
static unsigned pair_mode144,pair_hits144;
static SjSrvBtPair *push144(SjSrvBtHashedCache *c,void *a,void *b) {
    if(c->m_size==c->m_capacity)c->m_capacity=c->m_capacity?2*c->m_capacity:2;
    if(c->m_size>=1024)return NULL;
    SjSrvBtPair *p=&c->m_data[c->m_size++];
    *p=(SjSrvBtPair){a,b,NULL,NULL};
    return p;
}
static SjSrvBtPair *host144(void *self,void *a,void *b) {
    SjSrvBtHashedCache *c=self;
    ++pair_hits144;
    switch(pair_mode144) {
    case 0: return push144(c,a,b);
    case 1: return c->m_data;
    case 2: return NULL;
    case 3:
        push144(c,px144[4],px144[10]);push144(c,a,b);return NULL;
    case 4:
        sj_srv_bt_get_sidecar(self,0)->valid=0;
        return push144(c,a,b);
    case 5:
        pair_mode144=0;
        return sj_srv_bt_add_hook(self,a,b);
    case 6:
        /* Append a new tail but return a pre-existing entry. */
        push144(c,a,b);return c->m_data;
    case 7:
        c->m_size--;return NULL;
    case 8:
        tt_record(self,a,b);
        if(tt_seen==33)c->vtable[1]=(void*)tt_record;
        return push144(c,a,b);
    default: return NULL;
    }
}
static int chains144(SjSrvBtHashedCache *c) {
    SjSrvBtAdj *adj=sj_srv_bt_get_sidecar(c,0);
    if(!adj || !adj->valid || adj->tracked_size!=c->m_size)return 0;
    int head[48];
    for(int k=0;k<48;k++)head[k]=sj_srv_adj_head(adj,1000+k);
    /* Insertion is at the head. Compare backwards with the host array.
     * This also catches duplicate links, cycles and omissions. */
    for(int i=c->m_size-1;i>=0;--i){
        for(int j=1;j>=0;--j){
            int u=sj_srv_bt_proxy_uid(j?c->m_data[i].p1:c->m_data[i].p0)-1000;
            int n=2*i+j;
            if(u<0 || u>=48 || head[u]!=n)return 0;
            head[u]=adj->links[n].next;
            if(head[u]>=0 && (head[u]>=2*c->m_size || adj->links[head[u]].prev!=n))return 0;
        }
    }
    for(int k=0;k<48;k++)if(head[k]!=-1)return 0;
    return 1;
}
static void test_pairs144(void) {
    int n0=g_tests_run,bad=g_tests_failed;
    srv_bt_add_fn save=g_srv_orig_bt_add;
    g_srv_orig_bt_add=host144;
    for(int k=0;k<48;k++)*(int32_t *)(px144[k]+0x18)=1000+k;
    SjSrvBtHashedCache caches[SJ_SRV_BT_MAX_CACHES+1]={0};
    SjSrvBtHashedCache *c=&caches[0];
    c->m_data=pdata144;
    pair_hits144=pair_mode144=0;
    for(int k=0;k<256;k++){
        SjSrvBtPair *p=sj_srv_bt_add_hook(c,px144[k%16],px144[16+k/16]);
        CHECK(p==&pdata144[k] && pair_hits144==(unsigned)k+1 && chains144(c),"append and grow");
    }
    for(unsigned mode=1;mode<=7;mode++){
        unsigned hits=pair_hits144;
        int old=c->m_size;
        pair_mode144=mode;
        SjSrvBtPair *p=sj_srv_bt_add_hook(c,px144[32],px144[32+mode]);
        CHECK(pair_hits144==hits+1+(mode==5),"all nested add callbacks run exactly once");
        int expected[]={0,0,0,2,1,1,1,-1};
        CHECK(c->m_size==old+expected[mode],"callback size respected");
        CHECK(p==((mode==4 || mode==5)?&pdata144[old]:(mode==1 || mode==6)?pdata144:NULL),
              "callback return preserved");
        if(mode==4) {
            CHECK(!sj_srv_bt_get_sidecar(c,0)->valid,"invalidated table stays invalid");
            pair_mode144=2;
            sj_srv_bt_add_hook(c,px144[0],px144[1]);
        }
        CHECK(chains144(c),"sidecar matches all host pairs");
    }
    pair_mode144=2;
    push144(c,px144[47],px144[43]);
    sj_srv_bt_add_hook(c,px144[3],px144[4]);
    CHECK(chains144(c),"resync after out-of-band append");
    for(unsigned k=1;k<=SJ_SRV_BT_MAX_CACHES;k++){
        unsigned hits=pair_hits144;
        caches[k].m_data=pdata144;
        CHECK(!sj_srv_bt_add_hook(&caches[k],px144[1],px144[2]) && pair_hits144==hits+1,
              "full sidecar table retains callback");
        CHECK((sj_srv_bt_get_sidecar(&caches[k],0)!=NULL)==(k<SJ_SRV_BT_MAX_CACHES),
              "sidecar slot selection");
    }
    for(unsigned k=0;k<=SJ_SRV_BT_MAX_CACHES;k++)sj_srv_bt_free_sidecar(&caches[k]);
    void *vt[2]={NULL,(void *)sj_srv_bt_add_hook};
    c->m_size=0;c->vtable=vt;
    _Alignas(16) uint8_t bp[272]={0};
    uint8_t *owner=bp; *(void**)(bp+0xe0)=c;
    tt_used=tt_seen=tt_diff=tt_len=tt_mode=0;
    FlBoundsNode *tree0=tt_build(30,0,1);
    unsigned j=0;
    for(unsigned i=0;i<tt_used;i++)if(!tt_buf[i].right)tt_buf[i].left=(void *)px144[j++];
    tt_ref(NULL,tree0,tree0,&owner);
    pair_mode144=8;pair_hits144=0;
    fl_tt_walk(NULL,tree0,tree0,&owner);
    CHECK(tt_len==435 && tt_seen==tt_len && !tt_diff && *(uint32_t*)(bp+0xfc)==tt_len,
          "all ordered pairs delivered through a live vtable");
    CHECK(pair_hits144==33 && c->m_size==33 && chains144(c),"callback switch takes effect immediately");
    sj_srv_bt_free_sidecar(c);g_srv_orig_bt_add=save;
    printf("Pair callbacks 144: %d checks, %d failed\n",g_tests_run-n0,g_tests_failed-bad);
}
