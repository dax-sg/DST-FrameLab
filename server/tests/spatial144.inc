/* Cross-check independent membership and scalar float operations. No mask,
 * bitset, cached coordinate or fast tag routine is used by the oracle. */
enum { M144=2050,K144=18 };
typedef struct FlWorld144 {
    _Alignas(16) uint8_t ent[M144][0x230];
    uint32_t tags[M144][K144],key[K144],live[M144];
    void *member[M144];
    SjSrvFindEntItem expected[M144+1],got[M144+1];
    SjMsvcSpatialCell cell;
} FlWorld144;
static FlWorld144 z144;
static unsigned trials144;
static void tags144(unsigned i,uint32_t mask,int changed) {
    SjMsvcTagSet *t=(SjMsvcTagSet *)(z144.ent[i]+0x150);
    t->count=0;t->data=z144.tags[i];
    if(changed && (z144.live[i]&~mask))sj_srv_fe_on_remove_tag();
    for(unsigned k=0;k<K144;k++) if(mask&(1u<<k)) {
        t->data[t->count++]=z144.key[k];
        if(changed && !(z144.live[i]&(1u<<k)))sj_srv_fe_on_add_tag(z144.key[k]);
    }
    z144.live[i]=mask;
}
static int linear144(const SjMsvcTagSet *t,uint32_t value) {
    for(unsigned j=0;j<t->count;j++)if(t->data[j]==value)return 1;
    return 0;
}
static void scan_area144(SjMsvcSpatialCell *cells,unsigned cell_count,unsigned n,
                         float qx,float qy,float qz,float radius,const uint32_t *must,unsigned nm,
                         const uint32_t *cant,unsigned nc,const uint32_t *one,unsigned no,unsigned cap) {
    size_t count=0;
    for(unsigned i=0;i<n;i++) {
        const uint8_t *e=z144.member[i];
        if(e[0x20c])continue;
        const float *p=(const float *)(e+0x200);
        float x=qx-p[0],y=qy-p[1],z=qz-p[2];
        float d=x*x+y*y+z*z;
        if(!(d<=radius*radius))continue;
        const SjMsvcTagSet *t=(const SjMsvcTagSet *)(e+0x150);
        int ok=1,has=!no;
        for(unsigned j=0;j<nm;j++)if(!linear144(t,must[j]))ok=0;
        for(unsigned j=0;j<nc;j++)if(linear144(t,cant[j]))ok=0;
        for(unsigned j=0;j<no;j++)if(linear144(t,one[j]))has=1;
        if(ok && has)z144.expected[count++]=(SjSrvFindEntItem){d,*(const uint32_t *)(e+8)};
    }
    z144.got[cap].guid=0xfcece909u;
    size_t total=sj_srv_fe_scan_cells_raw(cells,cells+cell_count,8,qx,qy,qz,radius,
            must,nm,cant,nc,one,no,z144.got,cap);
    size_t used=(count<cap?count:cap);
    int ok=(total==count && z144.got[cap].guid==0xfcece909u &&
        !memcmp(z144.expected,z144.got,used*sizeof(SjSrvFindEntItem)));
    if(!ok)fprintf(stderr,"scan144 case=%u n=%u wanted=%zu got=%zu shape=%u/%u/%u\n",
                   trials144,n,count,total,nm,nc,no);
    CHECK(ok,"exact spatial count, order, cap and distance");
    ++trials144;
}
static void scan144(unsigned n,float radius,const uint32_t *must,unsigned nm,
                    const uint32_t *cant,unsigned nc,const uint32_t *one,unsigned no,unsigned cap) {
    z144.cell.ents.begin=z144.member;
    z144.cell.ents.end=z144.member+n;
    scan_area144(&z144.cell,1,n,4,.25f,4,radius,must,nm,cant,nc,one,no,cap);
}
/* Compare with a completely flat scalar scan over a 7x7 grid. Vary query
 * centers, radius and entity membership. No host cache or filter is shared
 * with the oracle. Also exercise both original opt-out paths. */
static void moving_grid144(uint32_t seed) {
    enum { WIDTH=7, CELLS=WIDTH*WIDTH, PER_CELL=39, ACTORS=CELLS*PER_CELL };
    SjMsvcSpatialCell cells[CELLS]={0};
    for(int g=0;g<CELLS;g++){
        SjMsvcSpatialCell *c=cells+g;
        c->cx=g/WIDTH-WIDTH/2;c->cz=g%WIDTH-WIDTH/2;
        c->ents.begin=z144.member+g*PER_CELL;c->ents.end=c->ents.begin+PER_CELL;
        for(unsigned j=0;j<PER_CELL;j++){
            unsigned i=g*PER_CELL+j;
            uint8_t *e=z144.ent[i];
            z144.member[i]=e; e[0x20c]=0;
            *(uint32_t *)(e+8)=i+70000;
            float *p=(float *)(e+0x200);
            p[0]=c->cx*8.f+(xorshift32(&seed)%64u)*.125f;
            p[1]=(xorshift32(&seed)%9u)*.125f;
            p[2]=c->cz*8.f+(xorshift32(&seed)%64u)*.125f;
            tags144(i,xorshift32(&seed)&((1u<<K144)-1u),0);
        }
    }
    for(unsigned mode=0;mode<3;mode++) {
        fl_tag_index=mode!=2;fl_groups_enabled=mode==0;
        sj_srv_fe_cell_snap_invalidate();fl_reset_tags();
        for(unsigned step=0;step<620;step++) {
            unsigned i=xorshift32(&seed)%ACTORS,j=xorshift32(&seed)%ACTORS;
            uint8_t *a=z144.member[i],*b=z144.member[j];
            float *pa=(float *)(a+0x200),*pb=(float *)(b+0x200);
            if(step%7==0 && i!=j) {
                float xyz[3];
                sj_srv_fe_on_pos_change(pa[0],pa[2],pb[0],pb[2],8.f);
                sj_srv_fe_on_pos_change(pb[0],pb[2],pa[0],pa[2],8.f);
                memcpy(xyz,pa,sizeof(xyz));memcpy(pa,pb,sizeof(xyz));memcpy(pb,xyz,sizeof(xyz));
                z144.member[i]=b;z144.member[j]=a;
                if(mode==2 || step%2==0)sj_srv_fe_cell_snap_invalidate();
            } else {
                float next=cells[i/PER_CELL].cx*8.f+(xorshift32(&seed)%64u)*.125f;
                sj_srv_fe_on_pos_change(pa[0],pa[2],next,pa[2],8.f);pa[0]=next;
            }
            if(step%10==0)a[0x20c]^=1;
            if(step%5==0)tags144(*(uint32_t *)(a+8)-70000,xorshift32(&seed)&0x3fffu,1);
            uint32_t *keys=z144.key;
            unsigned nm=step%4,nc=step%3,no=step%6;
            if(step%8==0)nm=no=0;
            float x=((int)(xorshift32(&seed)%513u)-256)*.125f;
            float z=((int)(xorshift32(&seed)%513u)-256)*.125f;
            float r=step%19==0?90.f:(xorshift32(&seed)%273u)*.125f;
            scan_area144(cells,CELLS,ACTORS,x,.25f,z,r,keys,nm,keys+3,nc,keys+8,no,
                         step%11==0?4:ACTORS);
        }
    }
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();
}
static void test_spatial144(void) {
    int initial=g_tests_run,fail=g_tests_failed;
    int old_index=fl_tag_index,old_groups=fl_groups_enabled;
    fl_tag_index=fl_groups_enabled=1;
    fl_reset_tags();sj_srv_fe_cell_snap_invalidate();
    uint32_t seed=0x806ea13du;
    uint32_t *key=z144.key;
    for(unsigned j=0;j<K144;j++)key[j]=311+151*j;
    while((fl_presence_slot(key[K144-2])&127u)!=(fl_presence_slot(key[0])&127u))++key[K144-2];
    key[K144-1]=key[K144-2]+1;
    while(fl_presence_slot(key[K144-1])!=fl_presence_slot(key[0]))++key[K144-1];
    for(unsigned i=0;i<M144;i++) {
        uint8_t *e=z144.ent[i];z144.member[i]=e;
        *(uint32_t *)(e+8)=10000u+i;
        float *p=(float *)(e+0x200);p[0]=(i%32)*.25f;p[1]=(i%7)*.125f;p[2]=(i%61)*.125f;
        tags144(i,1u|(i%31==0?2u:0u)|(i%23==0?4u:0u),0);
    }
    uint64_t look=fl_not_selected,join=fl_intersections,choice=fl_choices;
    scan144(257,10,key,2,NULL,0,NULL,0,257);
    CHECK(fl_intersections==join+1 && fl_not_selected-look==248,"second requirement reduces candidates");
    uint64_t dense=fl_dense_scan;
    scan144(257,10,NULL,0,NULL,0,key,2,257);
    CHECK(fl_dense_scan==dense+1 && choice==fl_choices,"dense union uses the full scan");
    /* A different tag with the same 7-bit bucket MUST be handled by
     * the exact matcher. The mask alone cannot reject these members. */
    unsigned same=K144-2;
    tags144(0,1u|(1u<<same),1);
    uint32_t alias[]={key[0],key[same]};
    sj_srv_fe_cell_snap_invalidate();
    look=fl_not_selected;
    scan144(257,10,alias,2,NULL,0,NULL,0,257);
    CHECK(fl_not_selected==look && z144.got[0].guid==10000,
          "colliding requirements keep candidates for the exact matcher");
    scan144(257,10,NULL,0,NULL,0,key+1,2,257);
    CHECK(fl_choices==choice+1,"one-of-only plan");
    /* Stale AND terms can be ignored. Stale OR requires the entire union to
     * be discarded, even if some old branches would still give matches. */
    tags144(1,3,1);
    scan144(257,10,key,2,NULL,0,NULL,0,257);
    scan144(257,10,key,1,NULL,0,key+1,2,257);
    scan144(257,10,NULL,0,NULL,0,key+1,2,257);
    tags144(0,0,1);scan144(257,10,key,2,NULL,0,NULL,0,257);
    fl_reset_tags();sj_srv_fe_cell_snap_invalidate();
    uint64_t moved=fl_xyz_cells,retagged=fl_xyz_retagged;
    scan144(257,10,NULL,0,key+4,1,NULL,0,257);
    tags144(13,17,1);
    float *x=(float *)(z144.ent[12]+0x200);
    sj_srv_fe_on_pos_change(x[0],x[2],1.f,2.f,8.f);
    x[0]=1.f;x[1]=.25f;x[2]=2.f;
    scan144(257,10,NULL,0,key+4,1,NULL,0,257);
    CHECK(fl_xyz_cells==moved+1 && fl_xyz_retagged==retagged,"coordinate refresh keeps additions visible");
    *(uint32_t *)(z144.ent[12]+8)=70123;
    tags144(12,33,0);sj_srv_fe_on_pos_change(1,2,2,2,8);x[0]=2.f;
    scan144(257,10,NULL,0,key+5,1,NULL,0,257);
    CHECK(fl_xyz_retagged==retagged+1,"replaced GUID refreshes its tag mask");
    tags144(12,33,1);
    void *temp=z144.member[0];z144.member[0]=z144.member[12];z144.member[12]=temp;
    moved=fl_xyz_cells;
    sj_srv_fe_on_pos_change(2,2,3,2,8);x[0]=3.f;
    scan144(257,10,NULL,0,NULL,0,NULL,0,257);
    CHECK(fl_xyz_cells==moved,"reordering blocks identity-based reuse");
    /* NaNs from other sources must not enter a sorted list on a hot scan
     * if the very same position would be excluded on a cold build. */
    x[1]=NAN;sj_srv_fe_on_pos_change(3,2,3,2,8);
    scan144(257,10,NULL,0,NULL,0,NULL,0,257);
    scan144(257,10,key+5,1,NULL,0,NULL,0,257);
    sj_srv_fe_cell_snap_invalidate();
    scan144(257,10,NULL,0,NULL,0,NULL,0,257);
    scan144(257,10,NULL,0,NULL,0,NULL,0,257);
    scan144(7,10,NULL,0,NULL,0,NULL,0,7);
    x[1]=.25f;
    const unsigned lengths[]={7,8,23,24,33,63,64,65,127,128,129,257,512,1023,1025,2047,2048,2049};
    for(unsigned li=0;li<sizeof(lengths)/sizeof(lengths[0]);li++) {
        unsigned n=lengths[li];
        sj_srv_fe_cell_snap_invalidate();fl_reset_tags();
        for(unsigned i=0;i<n;i++) {
            z144.member[i]=z144.ent[i];tags144(i,xorshift32(&seed)&((1u<<K144)-1),0);
        }
        for(unsigned trial=0;trial<800;trial++) {
            unsigned i=xorshift32(&seed)%n;uint8_t *e=z144.ent[i];
            if(trial%19==0) {
                unsigned j=xorshift32(&seed)%n;
                temp=z144.member[i];z144.member[i]=z144.member[j];z144.member[j]=temp;
            }
            if(trial%13==0)e[0x20c]^=1;
            if(trial%5==0)tags144(i,xorshift32(&seed)&((1u<<K144)-1),1);
            if(trial%17==0)sj_srv_fe_cell_snap_invalidate();
            float *p=(float *)(e+0x200);float ox=p[0],oz=p[2];
            p[0]=(xorshift32(&seed)%64)*.125f;p[1]=(xorshift32(&seed)%33)*.03125f;
            p[2]=(xorshift32(&seed)%64)*.125f;
            sj_srv_fe_on_pos_change(ox,oz,p[0],p[2],8.f);
            uint32_t req[32],deny[12],any[8];
            unsigned nm=trial%7,nc=trial%4,no=trial%6;
            if(!(trial%4))nm=no=0;
            if(trial%29==0){nm=32;nc=12;no=8;}
            for(unsigned k=0;k<nm;k++)req[k]=key[(trial%9==0)?2:xorshift32(&seed)%K144];
            for(unsigned k=0;k<nc;k++)deny[k]=key[xorshift32(&seed)%K144];
            for(unsigned k=0;k<no;k++)any[k]=key[xorshift32(&seed)%K144];
            scan144(n,(trial%8==0)?10.f:(xorshift32(&seed)%112)*.0625f,
                    req,nm,deny,nc,any,no,trial%11==0?0:trial%7==0?3:n);
        }
    }
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();
    moving_grid144(0x1cd127a3u);
    fl_tag_index=old_index;fl_groups_enabled=old_groups;
    printf("Spatial 144: %u ordered scalar comparisons, %d checks, %d failed\n",
            trials144,g_tests_run-initial,g_tests_failed-fail);
}
