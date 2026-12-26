/* Both roles use one reference fixture. No game binaries or recorded
 * addresses are used. Replacing a member leaves the vector itself intact. */
static void test_members_p12(void) {
    static _Alignas(16) uint8_t e[10][0x220];
    void *m[8];
    SjMsvcSpatialCell c={0};
    SjSrvFindEntItem got[10];
    c.ents.begin=m;c.ents.end=m+8;
    memset(e,0,sizeof(e));
    uint32_t labels[]={1,5,9};
    for(unsigned i=0;i<10;i++) {
        *(uint32_t*)(e[i]+8)=100+i;
        SjMsvcTagSet *t=(SjMsvcTagSet*)(e[i]+0x150);
        t->data=labels;t->count=3;
    }
#define P12_SCAN(sz,needle,n) sj_srv_fe_scan_cells_raw(&c,&c+1,(sz),0,0,0,3,needle,n,NULL,0,NULL,0,got,10)
    for(int opt=0;opt<2;opt++){
        fl_tag_index=opt;
        sj_srv_fe_cell_snap_invalidate();
        for(unsigned i=0;i<8;i++)m[i]=e[i];
        CHECK(P12_SCAN(8,NULL,0)==8,"P12 prime snapshot");
        m[2]=e[8];
        CHECK(P12_SCAN(8,NULL,0)==8 && got[2].guid==108,"P12 replaced member at fixed length");
        m[4]=e[9]; e[9][0x20c]=1;
        CHECK(P12_SCAN(8,labels,2)==7,"P12 replaced hidden member");
        *(float*)(e[3]+0x200)=NAN;
        sj_srv_fe_cell_snap_invalidate();
        CHECK(P12_SCAN(8,NULL,0)==6,"P12 NaN cold");
        CHECK(P12_SCAN(8,NULL,0)==6,"P12 NaN hot");
        CHECK(P12_SCAN(8,labels,2)==6,"P12 NaN tag");
        *(float*)(e[3]+0x200)=0;
    }
    uint64_t before=sj_srv_fe_get_cell_epoch();
    sj_srv_fe_on_pos_change(0.f,0.f,NAN,1.f,8.f);
    CHECK(sj_srv_fe_get_cell_epoch()!=before,"P12 invalid position retires snapshots");
    before=sj_srv_fe_get_cell_epoch();
    sj_srv_fe_on_pos_change(0.f,0.f,1.e35f,1.f,1.e-20f);
    CHECK(sj_srv_fe_get_cell_epoch()!=before,"P12 out-of-range cell retires snapshots");
    CHECK(P12_SCAN(INFINITY,NULL,0)==0,"P12 reject invalid cell size");
    CHECK(P12_SCAN(1.e-27f,NULL,0)==0,"P12 reject overflowing bounds");
    sj_srv_fe_cell_snap_invalidate();
    fl_tag_index=1;
#undef P12_SCAN
}
/* Synthetic signed sparse grid. The circle predicate only counts calls
 * for absent cells separately. Returned IDs must match a scalar rectangle,
 * with the same ordering, filtering and visitor termination point. */
typedef struct FlWideCheck {
    unsigned ids[256],n,stop;
} FlWideCheck;
static int fl_p12_circle_calls;
static uint8_t fl_p12_circle(void *sh,const float *c,float r,float x,float z,float hi,float hj){
    (void)sh;(void)hi;(void)hj;
    ++fl_p12_circle_calls;
    float dx=x-c[0],dz=z-c[1];
    return dx*dx+dz*dz<=r*r;
}
static uint8_t fl_p12_visit(void *ctx,void *ent){
    FlWideCheck *v=ctx;
    if(v->n>=256)return 0;
    v->ids[v->n++]=*(unsigned*)ent;return v->n<v->stop;
}
static void test_sparse_p12(void){
    enum {N=225};
    _Alignas(16) unsigned char map[128]={0};
    SjMsvcSpatialCell cells[N]={0};unsigned ids[N];void *ptrs[N];
    for(int i=0;i<N;++i){
        cells[i].cx=(i/15-7)*4;cells[i].cz=(i%15-7)*5;
        ptrs[i]=ids+i;ids[i]=i+1;
        cells[i].ents.begin=ptrs+i;cells[i].ents.end=ptrs+i+1;
    }
    *(SjMsvcSpatialCell**)(map+8)=cells;
    *(SjMsvcSpatialCell**)(map+16)=cells+N;
    *(float*)(map+0x38)=8;
    srv_cell_circle_fn save=g_srv_cell_circle_fn;
    srv_vec_insert_n_fn vec=g_srv_vec_insert_n;
    g_srv_cell_circle_fn=fl_p12_circle;
    g_srv_vec_insert_n=NULL;
    float radii[]={0,4,55,60,63.5f,64.f,68.f,80,160,1000000};
    for(int j=-6;j<=6;++j)for(unsigned q=0;q<sizeof(radii)/sizeof(*radii);++q)
    for(unsigned limit=1;limit<=256;limit*=16){
        float center[]={23.5f*j,-3.25f*j},radius=radii[q];
        int x0=(int)floorf((center[0]-radius)/8),x1=(int)floorf((center[0]+radius)/8);
        int z0=(int)floorf((center[1]-radius)/8),z1=(int)floorf((center[1]+radius)/8);
        FlWideCheck want={{0},0,limit},got={{0},0,limit};
        for(int i=0;i<N;++i){
            int x=cells[i].cx,z=cells[i].cz;
            if(x<x0||x>x1||z<z0||z>z1)continue;
            if(radius>=4 && !fl_p12_circle(map,center,radius,x*8,z*8,0,0))continue;
            if(!fl_p12_visit(&want,ptrs[i]))break;
        }
        fl_p12_circle_calls=0;
        sj_srv_spatial_query_impl(map,center,radius,&got,fl_p12_visit);
        CHECK(fl_p12_circle_calls<=N && !memcmp(&want,&got,sizeof(want)),"P12 sparse visitor order and stop");
    }
    g_srv_cell_circle_fn=save;g_srv_vec_insert_n=vec;
    memset(&g_srv_sh_cell_ht64,0,sizeof(g_srv_sh_cell_ht64));
}
