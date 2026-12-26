/* Checks run against the production bridge with in-memory stand-ins.
   Addresses in these mocks never refer to a running game. */
typedef struct { void **table; uint32_t type; } Fl117Comp;
static uint32_t fl117_type(void *p) { return ((Fl117Comp *)p)->type; }
static int fl117_calls;
static void *fl117_ptr;
static float fl117_float;
static void fl117_follow(void *p, uint32_t gid, const SjMsvcHashedString *sym,
                         const float xyz[3], uint8_t a, uint8_t b, uint16_t c) {
    CHECK(p==fl117_ptr && !gid && sym && !sym->hash && !sym->pad04 &&
          sym->debug_str && !sym->debug_str[0],"stop: empty stable symbol");
    CHECK(xyz && !xyz[0] && !xyz[1] && !xyz[2] && !a && !b && !c,"stop: vector and trailing flags");
    ++fl117_calls;
}
static void fl117_haunt(void *p, float v) {
    CHECK(p==fl117_ptr && v==fl117_float,"SetHaunted Win64 float argument");
    ++fl117_calls;
}
static void fl117_rot(void *p,float deg,uint8_t a,uint8_t b) {
    CHECK(p==fl117_ptr && deg==45.0f && a==1 && b==1,"rotation arguments");
    ++fl117_calls;
}
static void fl117_face(void *p,int32_t mode,uint8_t override) {
    CHECK(p==fl117_ptr && mode==1 && !override,"facing arguments");
    ++fl117_calls;
}
static void fl117_retire(void *p) {
    CHECK(p==fl117_ptr,"retire entity");
    ++fl117_calls;
}
static void fl117_parent(void *p,void *target,uint8_t keep) {
    CHECK(p==fl117_ptr && target && !keep,"simple SetParent");
    ++fl117_calls;
}
static void test_stability117(void) {
    int start=g_tests_run, fail=g_tests_failed;
    const uintptr_t prev_base=g_srv_base;
    const SjWin64EngineRvas *prev_rvas=g_srv_rvas;
    SjWin64EngineRvas m={0};
    _Alignas(8) uint8_t tr[0x250]={0}, phys[0x250]={0}, waker[0x98]={0};
    _Alignas(8) uint8_t ent[0x260]={0}, child[0x260]={0}, sim[0x140]={0}, st[0x40]={0}, em[0x2a0]={0};
    _Alignas(8) uint8_t cp[0x30]={0}, ep[0x30]={0}, other[0x30]={0}, pp[0x30]={0};
    void *children[]={child};
    void *vt[7]={[6]=(void*)fl117_type};
    const uint32_t tid=SJ_SRV_COMP_TYPEID_PHYSICS_WAKER;
    Fl117Comp low={vt,tid-1}, hit={vt,tid}, high={vt,tid+1};
    void *comps[]={&low,&hit,&high};
    m.direct.fn_fol_stop=(uintptr_t)fl117_follow;
    m.direct.fn_anim_set_haunted=(uintptr_t)fl117_haunt;
    m.direct.fn_tr_set_rot=(uintptr_t)fl117_rot;
    m.direct.fn_tr_set_facingmodel=(uintptr_t)fl117_face;
    m.direct.fn_ent_retire=(uintptr_t)fl117_retire;
    m.proxies.ent_set_parent_cpp=(uintptr_t)fl117_parent;
    g_srv_base=0; g_srv_rvas=&m;
    fl117_calls=0; fl117_ptr=tr;
    CHECK(sj_srv_dir_fol_stop(cp)==-1 && sj_srv_dir_anim_set_haunted(cp,1)==-1,"unresolved component");
    *(void**)(cp+8)=tr; *(void**)(tr+0x18)=ent;
#if FL_GAME_BUILD == 765779
    *(void**)(pp+8)=phys; *(void**)(phys+0x28)=tr;
#else
    *(void**)(pp+8)=phys; *(void**)(phys+0x68)=tr;
#endif
    *(void**)ep=ent; *(void**)(ep+8)=sim; *(void**)other=child;
    *(void**)(ent+0xf0)=sim; *(void**)(sim+0xb8)=st; *(void**)(sim+0x78)=em;
    CHECK(sj_srv_dir_fol_stop(cp)==0 && fl117_calls==1,"stop calls exactly once");
    fl117_float=1.0f;
    CHECK(sj_srv_dir_anim_set_haunted(cp,1)==0 && fl117_calls==2,"haunted on");
    fl117_float=0.0f;
    CHECK(sj_srv_dir_anim_set_haunted(cp,0)==0 && fl117_calls==3,"haunted off");
    CHECK(!sj_srv_dir_tr_set_rot(cp,45) && !sj_srv_dir_tr_set_fourfaced(cp) && fl117_calls==5,"simple rotation and facing");
    *(void**)(ent+0xb8)=child;
    CHECK(sj_srv_dir_tr_set_rot(cp,45)==-1 && sj_srv_dir_tr_set_fourfaced(cp)==-1,"rotation and platform children");
    CHECK(sj_srv_dir_tr_set_twofaced(cp)==0 && fl117_calls==5,"matching facing stays a no-op");
    CHECK(!sj_srv_setpos_safe(tr,NULL,0,0,0),"small move with platform children");
    *(void**)(ent+0xb8)=NULL;
#if FL_GAME_BUILD == 765779
    *(void**)(tr+0x28)=phys; *(void**)(phys+0x20)=waker; waker[0x50]=1;
#else
    *(void**)(tr+0x28)=phys; *(void**)(phys+0x60)=waker; waker[0x50]=1;
#endif
    CHECK(sj_srv_dir_tr_set_rot(cp,45)==-1 && sj_srv_dir_tr_set_fourfaced(cp)==-1 && fl117_calls==5,"enabled waker");
    waker[0x50]=0;
    CHECK(!sj_srv_dir_tr_set_rot(cp,45) && fl117_calls==6,"disabled waker");
    ent[0x1c9]=1; *(void***)(ent+0x88)=children; *(void***)(ent+0x90)=children+1;
    CHECK(sj_srv_setpos_safe(tr,NULL,0,0,0),"simple direct child");
    *(void**)(child+0xb8)=tr;
    CHECK(!sj_srv_setpos_safe(tr,NULL,0,0,0) && sj_srv_dir_phys_teleport(pp,0,0,0)==-1,"child on a platform");
    *(void**)(child+0xb8)=NULL; *(void**)(child+0x90)=tr;
    CHECK(!sj_srv_setpos_safe(tr,NULL,0,0,0) && sj_srv_dir_phys_teleport(pp,0,0,0)==-1,"deep subtree");
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"registered children");
    *(void**)(ent+0x88)=NULL;
    CHECK(!sj_srv_setpos_safe(tr,NULL,0,0,0),"partial child range");
    *(void**)(ent+0x90)=NULL;
    fl117_ptr=ent; fl117_calls=0; em[FL_EM_SLEEP]=1;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"same spawn tick and sleep enabled");
    *(uint32_t*)(sim+0x80)=1;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)<0 && !fl117_calls,"stale SetParent goes to the game");
    *(uint32_t*)(ep+0x14)=1; /* stock refresh */
    CHECK(!sj_srv_dir_ent_set_parent_r28(ep,other) && fl117_calls==1,"awake nonsleeping after spawn");
    ent[0x1c6]=1;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"may sleep");
    ent[0x1c6]=0; ent[0x1c4]=1;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"sleeping");
    ent[0x1c4]=0; ent[0x20c]=1;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"retired");
    ent[0x20c]=0; *(void**)(ent+0xc8)=child;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"current platform");
    *(void**)(ent+0xc8)=NULL; *(void**)(ent+0xb8)=child;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,other)==-1,"platform children");
    *(void**)(ent+0xb8)=NULL;
    CHECK(sj_srv_dir_ent_set_parent_r28(ep,ep)==-1,"self-parent rejected");
    CHECK(!sj_srv_dir_ent_set_parent_r28(ep,NULL) && fl117_calls==1,"same parent no mutation");
    *(void***)(ent+0x100)=comps; *(void***)(ent+0x108)=comps+3;
    CHECK(sj_srv_dir_ent_retire_r27(ep)==-1 && fl117_calls==1,"waker found in sorted components");
    comps[1]=NULL;
    CHECK(sj_srv_dir_ent_retire_r27(ep)==-1,"component missing");
    comps[1]=&high; *(void***)(ent+0x108)=comps+2;
    CHECK(!sj_srv_dir_ent_retire_r27(ep) && fl117_calls==2,"no waker");
    *(void**)(ent+0x108)=NULL;
    CHECK(sj_srv_dir_ent_retire_r27(ep)==-1 && fl117_calls==2,"partial component range");
    *(void**)(ent+0x100)=NULL; *(void**)(ent+0x1d0)=child;
    CHECK(sj_srv_dir_ent_retire_r27(ep)==-1 && fl117_calls==2,"networked entity");
    *(int32_t*)(st+0x20)=2;
    CHECK(!sj_srv_dir_ent_retire_r27(ep) && fl117_calls==2,"shutdown no-op");
    {
        lua_State L={0}, co={0}; global_State g={0}; TValue tv={0};
        setmref(L.glref,&g); setvmstate(&g,C);
        CHECK(fl_wake_init_allowed(&L),"idle cache init");
        setgcref(g.cur_L,obj2gco(&L)); setvmstate(&g,INTERP);
        CHECK(fl_wake_init_allowed(&L),"same Lua interpreter");
        setmref(g.jit_base,&tv);
        CHECK(!fl_wake_init_allowed(&L),"trace in Lua/C call");
        setmref(g.jit_base,NULL); setgcref(g.cur_L,obj2gco(&co));
        CHECK(!fl_wake_init_allowed(&L),"another coroutine");
        setgcref(g.cur_L,obj2gco(&L)); setvmstate(&g,GC);
        CHECK(!fl_wake_init_allowed(&L),"GC");
        setvmstate(&g,RECORD);
        CHECK(!fl_wake_init_allowed(&L),"recorder");
        setvmstate(&g,EXIT);
        CHECK(!fl_wake_init_allowed(&L),"trace exit");
        g.vmstate=1;
        CHECK(!fl_wake_init_allowed(&L),"active trace");
    }
    g_srv_rvas=prev_rvas; g_srv_base=prev_base; fl117_ptr=NULL;
    printf("Win64 stability 1.1.6/1.1.7: %d checks, %d failed\n",g_tests_run-start,g_tests_failed-fail);
}
