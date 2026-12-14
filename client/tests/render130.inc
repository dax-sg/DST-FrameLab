/* The two render paths must generate identical uploads. The GL imports below
 * are local test recorders, never loaded by the game. */
#include "render_fixture.inc"

static void test_render130(void) {
    uint32_t rng=0x7918273a;
    int valid=0,clipped=0;
    for(int i=0;i<80000;i++) {
        float p[16],c[6];
        for(int k=0;k<16;k++)p[k]=(int32_t)xorshift32(&rng)*0x1p-30f;
        for(int k=0;k<6;k++)c[k]=(int32_t)xorshift32(&rng)*0x1p-25f;
        if(i&1)p[15]=512;
        if(i%11==0){
            memset(p,0,sizeof(p));
            p[0]=p[5]=1;
            p[15]=i%3==0?.1f:(i%3==1?.10000001f:1.f);
            if(i%5==0)c[0]=c[1]=-0.f,c[3]=c[4]=0.f;
        }
        if(i%31==0){
            const uint32_t special[]={0x7f800000,0xff800000,0x7fc12345,1,0x80000000,0x7f7fffff,0,0xff812345};
            uint32_t bits=special[xorshift32(&rng)%8];
            memcpy(p+xorshift32(&rng)%16,&bits,4);
        }
        SjBloomRect a={0},b={0};
        int x=fl_project_scalar(p,c[0],c[1],c[2],c[3],c[4],c[5],&a);
        int y=fl_project8(p,c[0],c[1],c[2],c[3],c[4],c[5],&b);
        if(x)valid++;else clipped++;
        CHECK(x==y && !memcmp(&a,&b,sizeof(a)),"bloom 8 corners identical or same fallback");
    }
    CHECK(valid>10000 && clipped>10000,"both projection branches covered");
    uint8_t old[96]={0},cur[96]={0};
    for(int align=0;align<16;align++) {
        uint8_t *in=cur+align,*out=old+15-align;
        for(int i=0;i<64;i++)in[i]=xorshift32(&rng)&255;
        memcpy(out,in,64);
        for(int bit=0;bit<512;bit++) {
            in[bit/8]^=1U<<(bit%8);
            CHECK(!fl_same_or_store_matrix(out,in)&&memcmp(in,out,64)==0,"update every bit");
            CHECK(fl_same_or_store_matrix(out,in),"unchanged matrix");
        }
    }
    test_render_stream();
    memset(&fl_render_hints,0,sizeof(fl_render_hints));
    memset(&g_uc_slot_cache,0,sizeof(g_uc_slot_cache));
    FlRenderHints *r=&fl_render_hints;
    SjUniformSlotCache *sc=&g_uc_slot_cache;
    fl_validate_hints(r,sc,r,old,cur,5,7);
    uint32_t prev=sc->gen;
    fl_validate_hints(r,sc,r,old,cur,5,8);
    CHECK(sc->gen==prev,"appending preserves slots");
    fl_validate_hints(r,sc,r,old+1,cur,5,8);
    CHECK(sc->gen!=prev,"moving stacks invalidates");
    prev=sc->gen;
    fl_validate_hints(r,sc,r,old+1,cur+1,5,8);
    CHECK(sc->gen!=prev,"moving buckets invalidates");
    prev=sc->gen;
    fl_validate_hints(r,sc,r,old+1,cur+1,5,4);
    CHECK(sc->gen!=prev,"shrinking table invalidates");
    sc->gen=0xffffffffu;
    r->hint[7].key=91;
    fl_validate_hints(r,sc,r,old+1,cur+1,7,4);
    CHECK(sc->gen==1 && r->hint[7].key==0,"generation wrap resets hints");
    r->hint[2].key=201;
    g_uc_val_cache.sets[0].way[0].valid=1;
    ++fl_render_epoch;
    fl_render_boundary();
    CHECK(!sc->gen && !r->hint[2].key && !g_uc_val_cache.sets[0].way[0].valid,
          "VM reload clears all render caches");
    printf("Render 1.3: 80000 projections (%d valid, %d fallback), 8192 matrix bit changes\n",valid,clipped);
}
