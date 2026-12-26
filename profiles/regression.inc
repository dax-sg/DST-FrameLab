static void fl_guard_tests(void) {
    _Alignas(16) uint8_t ent[0x230]={0},comp[0x130]={0},ep[0x30]={0},cp[0x30]={0},sim[0x100]={0};
    uint8_t before[sizeof cp];
#if FL_EM_DEFERRED
    CHECK(sj_srv_em_update_pos_can_fast(ent,0,120000.0f,0,0),"finite move within deferred sleep threshold");
    CHECK(!sj_srv_em_update_pos_can_fast(ent,0,130000.0f,0,0),"defer large position change");
    CHECK(!sj_srv_em_update_pos_can_fast(ent,0,NAN,0,0),"delegate nonfinite position change");
    CHECK(!sj_srv_em_update_pos_can_fast(ent,1,2.0f,0,0),"normal wake rules still apply");
#endif
    *(uint32_t *)(ent+8)=42;
    *(uint32_t *)(sim+0x80)=1;
    *(void **)ep=ent;
    *(void **)(ep+8)=sim;
    *(uint32_t *)(ep+0x10)=42;
    *(uint32_t *)(ep+0x14)=1;
    *(void **)(comp+0x18)=ent;
    *(void **)(cp+8)=comp;
    *(void **)(cp+0x10)=sim;
    *(uint32_t *)(cp+0x18)=42;
    *(uint32_t *)(cp+0x1c)=1;
    CHECK(sj_srv_ent_resolve(ep)==ent && sj_srv_comp_resolve(cp)==comp,"valid proxy");
    CHECK(!sj_srv_ent_resolve(NULL)&& !sj_srv_comp_resolve(NULL),"null proxies");
    double rotation=17;
    for (unsigned pass=0;pass<3;pass++) {
        *(uint32_t *)(sim+0x80)=pass;
        *(void **)(cp+8)=pass==1 ? comp : (void *)(uintptr_t)1;
        *(void **)ep=pass==1 ? ent : (void *)(uintptr_t)1;
        *(uint32_t *)(ent+8)=43;
        memcpy(before,cp,sizeof cp);
        CHECK(sj_srv_dir_tr_get_rot(cp,&rotation)<0 && rotation==17,"GetRotation rejects stale owner");
        CHECK(sj_srv_dir_light_get_calcrad(cp,&rotation)<0 &&
              sj_srv_dir_light_get_falloff(cp,&rotation)<0 && rotation==17,
              "cave clock light getters delegate on stale generations");
        CHECK(!memcmp(before,cp,sizeof cp),"component proxy unchanged");
        memcpy(before,ep,sizeof ep);
        CHECK(!sj_srv_ent_resolve(ep)&& !memcmp(before,ep,sizeof ep),"stale entity remains stock-owned");
    }
    *(void **)(cp+8)=comp;
    *(uint32_t *)(ent+8)=42;
    *(uint32_t *)(sim+0x80)=1;
    ent[0x20c]=1;
    CHECK(!sj_srv_comp_resolve(cp),"retired owner");
    ent[0x20c]=0;
    CHECK(fl_shape_eligible(comp,1,1,2) && fl_shape_eligible(comp,2,1,0) &&
          fl_shape_eligible(comp,3,1,2),"ordinary shapes");
    for (int type=1;type<=3;type++) {
        double h=type==2 ? 0 : 2;
        CHECK(!fl_shape_eligible(comp,type,NAN,h)&&!fl_shape_eligible(comp,type,INFINITY,h)&&
              !fl_shape_eligible(comp,type,DBL_MAX,h)&&!fl_shape_eligible(comp,type,-1,h)&&
              !fl_shape_eligible(comp,type,DBL_MIN,h)&&!fl_shape_eligible(comp,type,1,NAN),"bad shape arguments");
    }
#if !FL_ABI_ORIGINAL
    *(void **)(comp+0x30)=ent;
    *(void **)(comp+0x38)=ent+8;
    int prev=g_srv_phys_update_active_hooked;
    g_srv_phys_update_active_hooked=1;
    CHECK(sj_srv_dir_phys_set_sphere(cp,1)<0 && sj_srv_dir_phys_set_capsule(cp,1,2)<0 &&
          sj_srv_dir_phys_set_cylinder(cp,1,2)<0 && !g_srv_phys_in_direct_bridge,
          "linked shapes delegate to stock before any side effect");
    *(void **)(comp+0x38)=ent;
    CHECK(fl_shape_eligible(comp,1,1,2),"allocated empty relation vector");
    g_srv_phys_update_active_hooked=prev;
#endif
    CHECK(fl_failed_group(-28)==(FL_LUNA|FL_DIRECT) && fl_failed_group(-11)==(1|64|256) &&
          !fl_failed_group(-10),"dependency masks");
}
