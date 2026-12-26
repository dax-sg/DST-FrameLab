/* P17 native regressions. Both targets use the production scanner and indexes. */
static unsigned fl_direct_key17(const SjMsvcSpatialCell *c) {
    uintptr_t k=(uintptr_t)c;
    return (unsigned)(((k>>5)^(k>>11)) & 63u);
}
static void fl_test_p17(void) {
    _Static_assert(sizeof(SjSrvFeCellSnapSlot)==56,"MRU fits in old padding");
    _Static_assert(SJ_SRV_FE_CELL_SNAP_SLOTS==64 && SJ_SRV_FE_CELL_SNAP_MAX_ENT==2048,"same capacity");
    _Static_assert(SJ_SRV_ANIM_BUILD_CACHE_SZ==64 && SJ_SRV_ANIM_ANIM_CACHE_SZ==128,"same capacity");
    static SjMsvcSpatialCell cells[512];
    static uint8_t data[3][9][0x240];
    void *items[3][8];
    SjMsvcSpatialCell *c[3]={0};
    int found=0;
    for(unsigned i=0;i<512 && found<3;i++)
        if(fl_direct_key17(cells+i)==fl_direct_key17(cells)) c[found++]=cells+i;
    CHECK(found==3,"three cells with the same original slot");
    if(found!=3)return;
    sj_srv_fe_cell_snap_invalidate();
    SjSrvFindEntItem results[10];
    for(unsigned j=0;j<3;j++){
        for(int i=0;i<9;i++){
            *(uint32_t*)(data[j][i]+8)=1000+j*10+i;
            if(i<8)items[j][i]=data[j][i];
        }
        c[j]->ents.begin=items[j]; c[j]->ents.end=items[j]+8;
    }
    for(unsigned i=0;i<68;i++){
        const unsigned j=i==67 ? 2 : i%2;
        unsigned slot=fl_snap_choose(&fl_space,c[j]);
        if(i>=2 && i<67)CHECK(fl_space.snaps[slot].cell==c[j],"alternating cells coexist");
        size_t n=sj_srv_fe_scan_cells_raw(c[j],c[j]+1,8,0,0,0,6,NULL,0,NULL,0,NULL,0,results,10);
        CHECK(n==8 && results[0].guid==1000+j*10,"collision never mixes identity");
    }
    CHECK(fl_space.snaps[fl_snap_choose(&fl_space,c[0])].cell==c[0] &&
          fl_space.snaps[fl_snap_choose(&fl_space,c[1])].cell!=c[1],"cold cell evicted");
    items[0][0]=data[0][8];
    size_t n=sj_srv_fe_scan_cells_raw(c[0],c[0]+1,8,0,0,0,6,NULL,0,NULL,0,NULL,0,results,10);
    CHECK(n==8 && results[0].guid==1008,"same vector, replaced live member");
    sj_srv_fe_cell_snap_invalidate();
    CHECK(!fl_space.snaps[fl_snap_choose(&fl_space,c[0])].cell,"invalidation clears pair");
    CHECK(fl_space.filled_pairs==0,"invalidate clears sparse pair membership");
    /* Populate through the real scan, including pair 31. A second
       invalidation with no intervening scans must still reset tag state. */
    static SjMsvcSpatialCell full[4096];
    uint64_t present=0;
    for(unsigned i=0;i<4096 && present!=UINT64_MAX;++i) {
        SjMsvcSpatialCell *cur=full+i;
        unsigned key=fl_direct_key17(cur);
        if(present&(UINT64_C(1)<<key))continue;
        cur->ents.begin=items[1];cur->ents.end=items[1]+8;
        size_t got=sj_srv_fe_scan_cells_raw(cur,cur+1,8,0,0,0,6,NULL,0,NULL,0,NULL,0,results,10);
        CHECK(got==8 && results[0].guid==1010 && fl_space.snaps[key].cell==cur,
              "real populate reaches its own primary");
        present|=UINT64_C(1)<<key;
    }
    CHECK(present==UINT64_MAX && fl_space.filled_pairs==UINT32_MAX,"all 64 slots tracked");
    const size_t keep=fl_space.bytes;
    const uint64_t prior_epoch=fl_space.epoch;
    sj_srv_fe_cell_snap_invalidate();
    for(unsigned i=0;i<64;++i) {
        const SjSrvFeCellSnapSlot *slot=fl_space.snaps+i;
        CHECK(!slot->cell && !slot->cell_begin && !slot->cell_end && !slot->epoch &&
              !slot->pos_epoch && !slot->pair_mru && !slot->count && slot->items && slot->cap>=8,
              "invalidate clears every filled header but preserves storage");
    }
    fl_space.added=1;
    sj_srv_fe_cell_snap_invalidate();
    CHECK(!fl_space.filled_pairs && fl_space.bytes==keep && fl_space.epoch==prior_epoch+2 && !fl_space.added,
          "empty reset preserves capacity and advances generation");
    int owner=0,other=0,hit=0;
    SjMsvcBuildEntry b[5]={0};
    SjMsvcBankEntry bank[1]={0};
    SjMsvcAnimEntry a[5]={0};
    bank->hash=42;bank->anim_beg=a;bank->anim_end=a+5;
    sj_srv_anim_cache_reset();
    uint32_t k=1,used[128]={0};
    unsigned first=(42u ^ 2654435761u);
    first=(first^(first>>16))&127u;
    for(unsigned i=0;i<4;i++){
        b[i].hash=1+64*i;b[i].build_ptr=&a[i];
        while(k<65536){
            unsigned x=42u^(k*2654435761u);
            if(((x^(x>>16))&127u)==first && !used[fl_anim_slot(42,k)])break;
            k++;
        }
        CHECK(k<65536,"old animation collision fixture");
        used[fl_anim_slot(42,k)]=1;
        a[i].hash=k++;
        sj_srv_anim_cache_store_build(&owner,b,b+5,b[i].hash,i);
        sj_srv_anim_cache_store_anim(&owner,bank,bank+1,42,a[i].hash,0,i);
    }
    for(unsigned i=0;i<65;i++){
        unsigned j=i%4;
        CHECK(sj_srv_anim_cache_lookup_build(&owner,b,b+5,b[j].hash,&hit)==&a[j] && hit,"old build aliases split");
        CHECK(sj_srv_anim_cache_lookup_anim(&owner,bank,bank+1,42,a[j].hash,&hit)==&a[j] && hit,"old animation aliases split");
    }
    uint32_t h=b[3].hash+1;
    while(h<65536 && fl_build_slot(h)!=fl_build_slot(1))h++;
    CHECK(h<65536,"forced new build alias");
    b[4].hash=h;b[4].build_ptr=&a[4];
    while(k<131072 && fl_anim_slot(42,k)!=fl_anim_slot(42,a[0].hash))k++;
    CHECK(k<131072,"forced new animation alias");
    a[4].hash=k;
    sj_srv_anim_cache_store_build(&owner,b,b+5,b[4].hash,4);
    sj_srv_anim_cache_store_anim(&owner,bank,bank+1,42,a[4].hash,0,4);
    for(unsigned i=0;i<5;i++){
        void *build=sj_srv_anim_cache_lookup_build(&owner,b,b+5,b[i].hash,&hit);
        CHECK(hit==(i!=0) && build==(i?&a[i]:NULL),"new build collision yields a miss or exact result");
        const void *clip=sj_srv_anim_cache_lookup_anim(&owner,bank,bank+1,42,a[i].hash,&hit);
        CHECK(hit==(i!=0) && clip==(i?&a[i]:NULL),"new clip collision yields a miss or exact result");
    }
    CHECK(!sj_srv_anim_cache_lookup_build(&other,b,b+5,b[2].hash,&hit) && !hit,"wrong manager");
    sj_srv_anim_cache_store_build(&owner,b,b+5,b[2].hash,UINT32_MAX);
    CHECK(!sj_srv_anim_cache_lookup_build(&owner,b,b+5,b[2].hash,&hit) && !hit,"stale index");
    uint32_t old=a[2].hash; a[2].hash=0;
    CHECK(!sj_srv_anim_cache_lookup_anim(&owner,bank,bank+1,42,old,&hit)&&!hit,"in-place replacement");
    sj_srv_anim_cache_reset();
    CHECK(!sj_srv_anim_cache_lookup_build(&owner,b,b+5,b[4].hash,&hit) && !hit,"reset clears build cache");
    CHECK(!sj_srv_anim_cache_lookup_anim(&owner,bank,bank+1,42,a[4].hash,&hit)&&!hit,"reset clears clip cache");
    printf("[P17] cache collisions, eviction, live members and invalidation\n");
}
