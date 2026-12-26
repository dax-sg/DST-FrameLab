/* Local callbacks and ordinary memory objects only. Exercise the same public
 * manager route and the uninterrupted Bullet route without a game process. */
typedef struct FlMotionFixture {
    _Alignas(16) uint8_t ent[768],tr[768],sim[256],mgr[768],sh[128],head[80],node[80];
    unsigned sh_calls,em_calls,forwarded,listener,stock;
    float xz[2];
} FlMotionFixture;
static FlMotionFixture mv144;
static void move144_sh(void *sh,void *e,const float *xz) {
    CHECK(sh==mv144.sh && e==mv144.ent,"spatial move target");
    ++mv144.sh_calls; memcpy(mv144.xz,xz,sizeof(mv144.xz));
}
static void move144_em(void *mgr,void *e,const float *a,const float *b) {
    CHECK(mgr==mv144.mgr && e==mv144.ent && a && b,"ordinary manager route");
    ++mv144.em_calls;
}
static void move144_forward(void *mgr,void *e,const float *a,const float *b) {
    ++mv144.forwarded;
    sj_srv_em_update_ent_pos_hook(mgr,e,a,b);
}
static void move144_stock(void *tr,const float *p) {
    CHECK(tr==mv144.tr && p,"stock transform route");
    ++mv144.stock;
}
static void move144_listen(void *ctx,const float *mat) {
    FlMotionFixture *x=ctx;
    CHECK(x==&mv144 && (void *)mat==x->tr+0x90 && mat[3]==2.f && x->mgr[FL_EM_DIRTY],
          "listener observes updated transform and wake flag");
    ++x->listener;
    *(void**)(x->ent+0x118)=NULL;
    const float dest[]={17.f,.5f,-.25f};
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,dest,move144_stock);
}
static void test_motion144(void) {
    int n0=g_tests_run,bad=g_tests_failed;
    uint32_t seed=0x816bd0c1u;
    float sizes[]={8.f,3.25f,1.f,.1f,128.f,5.714f};
    for(unsigned i=0;i<30000;i++) {
        float x[4];int32_t ref[4];
        float cell=sizes[i%6];
        for(unsigned j=0;j<4;j++) {
            int z=(int)(xorshift32(&seed)%40001)-20000;
            x[j]=(i%3==1)?(z*.03125f):z*cell;
            if(i%3==0)x[j]=nextafterf(x[j],(j&1)?-INFINITY:INFINITY);
            ref[j]=(int32_t)floorf(x[j]/cell);
        }
        if(i%7==0){x[0]=x[2];x[1]=x[3];ref[0]=ref[2];ref[1]=ref[3];}
        unsigned l=sj_srv_fe_pos_bucket(ref[0],ref[1]),r=sj_srv_fe_pos_bucket(ref[2],ref[3]);
        uint32_t pl=fl_space.pos_epoch[l],pr=fl_space.pos_epoch[r];
        unsigned both=ref[0]!=ref[2] || ref[1]!=ref[3];
        FlGridPoint q=fl_note_move(x[0],x[1],x[2],x[3],cell);
        CHECK(q.x==ref[2] && q.z==ref[3] &&
            fl_space.pos_epoch[l]==pl+1u+(l==r && both) &&
            fl_space.pos_epoch[r]==pr+both+(l==r),"grid floor and bucket epochs agree with scalar");
    }
    uint64_t epoch=fl_space.epoch;
    CHECK(fl_note_move(0,0,NAN,1,8).x==INT32_MIN && fl_note_move(0,1,1,1,0).x==INT32_MIN &&
          fl_note_move(0,0,INFINITY,0,4).x==INT32_MIN &&
          fl_note_move(0,0,FLT_MAX,0,1).x==INT32_MIN && fl_space.epoch==epoch+4,
          "invalid grid never converted to an integer");
    const uintptr_t base=g_srv_base;
    const SjWin64EngineRvas *orig=g_srv_rvas;
    const FlChange *saved=fl_em_site;
    const float oldsz=fl_space.last_size;
    srv_em_upd_pos_fn pe=g_srv_orig_em_upd_pos;
    srv_sh_upd_pos_fn ps=g_srv_orig_sh_upd_pos;
    SjWin64EngineRvas r={0};FlChange site={0};uint8_t stamp[FL_EM_ENTRY_SIZE]={1,2,3};
    site.address=stamp;site.length=sizeof(stamp);memcpy(site.after,stamp,sizeof(stamp));
    r.spatial.em_upd_ent_pos=(uintptr_t)stamp;
    r.bullet.tr_set_listener=(uintptr_t)move144_listen;
    g_srv_base=0;g_srv_rvas=&r;fl_em_site=&site;
    g_srv_orig_em_upd_pos=move144_em;g_srv_orig_sh_upd_pos=move144_sh;
    CHECK(fl_em_is_ours(stamp),"own dispatch recognized");
    stamp[FL_EM_ENTRY_SIZE-1]++;CHECK(!fl_em_is_ours(stamp),"superseded dispatch rejected");stamp[FL_EM_ENTRY_SIZE-1]--;
    site.length=FL_EM_ENTRY_SIZE-1;CHECK(!fl_em_is_ours(stamp),"split entry rejected");site.length=FL_EM_ENTRY_SIZE;
    FlMotionFixture *x=&mv144;memset(x,0,sizeof(*x));
    *(void **)(x->ent+0xf0)=x->sim;
    *(void **)(x->sim+0x78)=x->mgr;
    *(void **)(x->mgr+FL_EM_GRID)=x->sh;
    *(void **)(x->ent+0x1f0)=x->tr+0x20;
    *(void **)(x->sh+0x28)=x->head;
    *(void **)(x->head+8)=x->node;x->head[0x29]=1;
    *(void **)x->node=x->head;*(void **)(x->node+0x10)=x->head;
    *(void **)(x->node+0x18)=x->ent;
    x->ent[0x1c9]=1;
    for(int i=0;i<=15;i+=5) {
        ((float *)(x->tr+0x90))[i]=1.f; ((float *)(x->tr+0xd0))[i]=1.f;
    }
    *(float *)(x->sh+0x38)=fl_space.last_size=8.f;
    uint64_t j=fl_motion_joined,reuse=fl_motion_reused;
    uint32_t before=sj_srv_fe_get_pos_epoch(0,0);
    float p[3]={1.f,.125f,2.f};
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(!x->sh_calls && !x->em_calls && !x->stock &&
          fl_motion_joined==j+1 && fl_motion_reused==reuse+1 &&
          sj_srv_fe_get_pos_epoch(0,0)==before+1 &&
          !memcmp(x->tr+0x50,p,12) && !memcmp(x->ent+0x200,p,12),
          "in-cell move invalidates exactly once");
    p[0]=8.f;p[2]=-.25f;before=sj_srv_fe_get_pos_epoch(1,-1);
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->sh_calls==1 && x->xz[0]==8 && x->xz[1]==-.25f &&
          sj_srv_fe_get_pos_epoch(1,-1)==before+1,"crossing keeps both buckets and original coordinates");
    *(float *)(x->sh+0x38)=4.f;
    p[0]=5.f;p[2]=.25f;reuse=fl_motion_reused;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->sh_calls==2 && fl_motion_reused==reuse,"other spatial grid recomputes cell");
    *(float *)(x->sh+0x38)=8.f;
    float other[3]={1.f,1.f,1.f};
    *(float *)(x->ent+0x200)=18.f;
    sj_srv_em_update_ent_pos_hook(x->mgr,x->ent,p,other);
    CHECK(fl_motion_reused==reuse && x->sh_calls==3 && x->xz[0]==18.f,"live cached position takes precedence");
    x->mgr[FL_EM_SLEEP]=1;p[0]=12.f;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->em_calls==1,"wake-sensitive move reaches manager");
    x->mgr[FL_EM_SLEEP]=0;x->ent[0x1c9]=0;p[0]=11.f;
    before=sj_srv_fe_get_pos_epoch(1,0);
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->em_calls==1 && x->sh_calls==3 && sj_srv_fe_get_pos_epoch(1,0)==before+1,"inactive manager still invalidates");
    x->ent[0x1c9]=1;*(void**)(x->ent+0xb0)=x;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->stock==1,"platform children use stock transform");
    *(void**)(x->ent+0xb0)=NULL;
    _Alignas(16) uint8_t child[0x220]={0};
    void *kids[]={child};
    *(void ***)(x->ent+0x88)=kids;*(void ***)(x->ent+0x90)=kids+1;
    j=fl_motion_joined;p[0]=3.f;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->stock==1 && fl_motion_joined==j+1,"classified child can reuse checks");
    *(void **)(child+0x1d8)=x->tr;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->stock==2 && fl_motion_joined==j+1,"transform child cannot reuse checks");
    *(void ***)(x->ent+0x88)=NULL;*(void ***)(x->ent+0x90)=NULL;
    r.spatial.em_upd_ent_pos=(uintptr_t)move144_forward;
    j=fl_motion_joined;p[0]=2.f;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->forwarded==1 && fl_motion_joined==j,"other owner receives movement");
    *(void**)(x->ent+0x118)=x;x->mgr[FL_EM_DIRTY]=0;
    sj_srv_bt_sync_setpos_fast(x->tr,x->ent,p,move144_stock);
    CHECK(x->listener==1 && x->forwarded==3 && x->xz[0]==17 && x->xz[1]==-.25f &&
          fl_motion_joined==j,"nested listener position is visible to outer manager");
    /* Both subtrees of a unique-key map, an absent key and a cell change.
     * Do not reuse the result across a host edit to the tree. */
    _Alignas(16) uint8_t parent[80]={0};
    unsigned calls=x->sh_calls;
    const float here[2]={1.f,3.f};
    *(void **)(x->head+8)=parent;
    *(uintptr_t *)(parent+0x18)=(uintptr_t)x->ent+8;
    *(void **)parent=x->node;*(void **)(parent+0x10)=x->head;
    sj_srv_sh_update_ent_pos_hook(x->sh,x->ent,here);
    CHECK(x->sh_calls==calls,"live left member found");
    *(uintptr_t *)(parent+0x18)=(uintptr_t)x->ent-8;
    *(void **)parent=x->head;*(void **)(parent+0x10)=x->node;
    sj_srv_sh_update_ent_pos_hook(x->sh,x->ent,here);
    CHECK(x->sh_calls==calls,"live right member found");
    *(void **)(parent+0x10)=x->head;
    sj_srv_sh_update_ent_pos_hook(x->sh,x->ent,here);
    CHECK(x->sh_calls==calls+1,"unmapped entity delegates to host");
    *(void **)(parent+0x10)=x->node;
    *(int32_t *)(x->node+0x24)=-1;
    sj_srv_sh_update_ent_pos_hook(x->sh,x->ent,here);
    CHECK(x->sh_calls==calls+2,"changed membership delegates to host");
    g_srv_base=base;g_srv_rvas=orig;fl_em_site=saved;
    g_srv_orig_em_upd_pos=pe;g_srv_orig_sh_upd_pos=ps;fl_space.last_size=oldsz;
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();
    printf("Motion 144: %d checks, %d failed\n",g_tests_run-n0,g_tests_failed-bad);
}
