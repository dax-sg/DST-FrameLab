/* Exercise both motion entry points and both Retire routes with live mock
   storage. Only the mock identity changes. No entity is actually freed. */
static int fl124_calls, fl124_clear;
static float fl124_xyz[3];
static void fl124_move(void *self, const float pos[3]) {
    CHECK(self && pos, "motion arguments");
    memcpy(fl124_xyz,pos,sizeof(fl124_xyz));
    ++fl124_calls;
}
static void fl124_teleport(void *self,const float pos[3],uint8_t update) {
    CHECK(update==1,"teleport update");
    fl124_move(self,pos);
}
static void fl124_history(void *self) {
    CHECK(self!=NULL,"clear history once per teleport");
    ++fl124_clear;
}
static void fl124_count(void *self) {
    if (self) ++fl124_calls;
}
static int fl124_original(lua_State *L) {
    CHECK(L->top==L->base+2,"original gets self and all arguments");
    ++fl124_calls;
    return 1;
}
static void test_stability124(void) {
    const int start=g_tests_run, fails=g_tests_failed;
    const uintptr_t base=g_srv_base;
    const SjWin64EngineRvas *prior=g_srv_rvas;
    const int driven=g_srv_pu_ent_driven_ok;
    SjWin64EngineRvas r={0};
    _Alignas(16) uint8_t ent[768]={0}, tr[768]={0}, phys[512]={0}, sim[512]={0};
    _Alignas(16) uint8_t mgr[768]={0}, state[80]={0}, proxy[64]={0}, tp[64]={0}, pp[64]={0};
    r.direct.fn_tr_set_pos=(uintptr_t)fl124_move;
    r.direct.fn_phys_set_pos=(uintptr_t)fl124_teleport;
    r.direct.fn_phys_clr_hist=(uintptr_t)fl124_history;
    r.direct.fn_ent_retire=(uintptr_t)fl124_count;
    g_srv_base=0; g_srv_rvas=&r;
    *(void**)(tp+8)=tr; *(void**)(pp+8)=phys;
#if FL_GAME_BUILD == 765779
    *(void**)(phys+0x28)=tr; *(void**)(tr+0x18)=ent;
#else
    *(void**)(phys+0x68)=tr; *(void**)(tr+0x18)=ent;
#endif
    *(void**)(ent+0xf0)=sim; *(void**)(sim+0x78)=mgr;
    *(void**)(sim+0xb8)=state; *(void**)(proxy+8)=sim;
    ent[0x1c9]=mgr[FL_EM_SLEEP]=1;
    for (int axis=0; axis<3; ++axis) {
        float *local=(float*)(tr+0x38), *world=(float*)(tr+0x50);
        for (int t=0;t<2;++t) {
            for (int i=0;i<4;++i) {
                local[axis]=(i&2)?4.0f:0.0f;
                world[axis]=(i&1)?4.0f:0.0f;
                fl124_calls=fl124_clear=0;
                int rc=t?sj_srv_dir_phys_teleport(pp,0,0,0):sj_srv_dir_tr_set_pos(tp,0,0,0);
                int ok=(i&1)==0;
                CHECK(rc==(ok?0:-1) && fl124_calls==ok && fl124_clear==t*ok,
                      "world displacement decides whether the call is safe");
            }
        }
        local[axis]=world[axis]=0;
    }
    *(float*)(tr+0x50)=5.0f;
    CHECK(sj_srv_dir_tr_set_pos(tp,6,0,0)==0 && fl124_xyz[0]==6 && !fl124_xyz[1] && !fl124_xyz[2],
          "exact movement threshold keeps target unchanged");
    CHECK(sj_srv_dir_phys_teleport(pp,6.001,0,0)==-1,"movement beyond threshold");
    CHECK(sj_srv_dir_phys_teleport(pp,5,0,0)==0 && fl124_xyz[0]==5,"teleport preserves target");
    *(void**)(ent+0xa0)=state;
    CHECK(sj_srv_dir_tr_set_pos(tp,5,0,0)==-1,"still parented");
    *(void**)(ent+0xa0)=NULL;

    lua_State L={0}; TValue stack[4]={{0}};
    L.base=stack;
    for (int i=0;i<6;++i) {
        *(void**)proxy=i==5?NULL:ent;
        *(uint32_t*)(ent+8)=i>=3?UINT32_MAX:37;
        *(uint32_t*)(proxy+16)=i==0?37:(i==4?UINT32_MAX:39);
        *(uint32_t*)(sim+0x80)=i==2?2:1;
        *(uint32_t*)(proxy+0x14)=1;
        fl124_calls=0;
        CHECK(!sj_srv_dir_ent_retire_r27(proxy) && fl124_calls==(i==0),"retire identity check");
        CHECK(*(void**)proxy==(i==5?NULL:ent) && *(uint32_t*)(proxy+0x14)==1,"failed retire leaves proxy intact");
        *(void**)proxy=i==5?NULL:ent;
        *(uint32_t*)(proxy+0x14)=1;
        L.top=L.base+2; fl124_calls=0;
        CHECK(fl_retire_fallback(&L,proxy,fl124_original)==(i==0) && fl124_calls==(i==0),
              "only valid proxies reach the original method");
        CHECK(L.top==L.base+(i==0?2:0),"stale retire has no results");
    }
    *(void**)proxy=ent; *(uint32_t*)(ent+8)=*(uint32_t*)(proxy+16)=37;
    *(void**)(ent+0x1d0)=state;
    L.top=L.base+2; fl124_calls=0;
    CHECK(sj_srv_dir_ent_retire_r27(proxy)==-1 && !fl124_calls,"networked retire declines");
    CHECK(fl_retire_fallback(&L,proxy,fl124_original)==1 && fl124_calls==1,"one original call");
    *(uint32_t*)(ent+8)=UINT32_MAX;
    CHECK(!fl_retire_fallback(&L,proxy,fl124_original) && fl124_calls==1,"same tick second retire");
    *(void**)(ent+0x1d0)=NULL;

    _Alignas(16) uint8_t comp[128]={0}, pool[128]={0};
    void *vtbl[6]={[4]=(void*)fl124_count};
    void *pools[]={pool}, *members[9], *list[]={ent}, *comps[]={comp};
    *(void**)comp=vtbl; *(void**)(comp+0x18)=ent;
    for (int j=0;j<9;j++) members[j]=comp;
    *(void***)(pool+0x10)=members;
    *(void***)(mgr+0xa0)=pools; *(void***)(mgr+0xa8)=pools+1;
    *(void***)(ent+0x100)=comps; *(void***)(ent+0x108)=comps+1;
    r.core.vtbl_soundemitter=(uintptr_t)vtbl;
    SjMsvcPtrVec filter={NULL,list,list+1,list+1};
    for (int loop=0;loop<2;loop++) {
        g_srv_pu_ent_driven_ok=loop;
        *(void***)(pool+0x18)=members+(loop?9:1);
        for (int i=0;i<2;i++) {
            *(uint32_t*)(ent+8)=i?UINT32_MAX:37;
            fl124_calls=0;
            sj_srv_post_update_components(mgr,&filter);
            CHECK(fl124_calls==!i && mgr[FL_EM_SLEEP],"filtered update skips retired entries");
        }
    }
    g_srv_pu_ent_driven_ok=driven; g_srv_base=base; g_srv_rvas=prior;
    printf("Win64 stability 1.2.4: %d checks, %d failed\n",g_tests_run-start,g_tests_failed-fails);
}
