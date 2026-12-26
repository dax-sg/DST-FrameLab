/* Differential checks against a scalar scan over all entities, including
 * signed cell coordinates and exact boundaries. No game process required. */
/* First and last addressable words border inaccessible pages. In particular
 * n=0, 1..3, unaligned starts and lengths immediately above 4, 8 and 16. */
static void test_short_tags_130(void) {
    SYSTEM_INFO sys;
    GetSystemInfo(&sys);
    size_t page=sys.dwPageSize;
    uint8_t *zone=VirtualAlloc(NULL,page*3,MEM_RESERVE,PAGE_NOACCESS);
    CHECK(zone!=NULL,"short-tag guard region");
    if(!zone)return;
    uint8_t *buf=VirtualAlloc(zone+page,page,MEM_COMMIT,PAGE_READWRITE);
    CHECK(buf!=NULL,"short-tag data page");
    if(!buf){VirtualFree(zone,0,MEM_RELEASE);return;}
    uint32_t words[36];
    for(unsigned i=0;i<36;i++)words[i]=i*0x9e3779b1u;
    words[2]=0xffffffffu;
    words[3]=0x80000000u;
    for(unsigned side=0;side<2;side++)for(unsigned n=0;n<=32;n++){
        uint32_t *a=side?(uint32_t *)(buf+page)-n:(uint32_t *)buf;
        for(unsigned i=0;i<n;i++)a[i]=words[i];
        for(unsigned j=0;j<36;j++){
            int seen=0;
            for(unsigned t=0;t<n;t++)seen|=(a[t]==words[j]);
            CHECK(fl_has_short_tag(a,n,words[j])==seen,"tag boundaries and high bits");
            CHECK(sj_srv_tagset_has_tag(a,n,words[j])==seen,"short-tag dispatch");
            for(unsigned k=0;k<36;k++) {
                int deny=0;
                for(unsigned t=0;t<n;t++)deny|=(a[t]==words[k]);
                int hit=sj_srv_find_ent_match_tags_sse2(a,n,words+j,1,words+k,1,NULL,0);
                CHECK(hit==(seen&&!deny),"single required and prohibited tag");
                uint32_t pair[2]={words[j],words[k]};
                CHECK(sj_srv_find_ent_match_tags_sse2(a,n,pair,2,NULL,0,NULL,0)==(seen&&deny),
                      "P12 two required tags at guarded boundaries");
                CHECK(sj_srv_find_ent_match_tags_sse2(a,n,NULL,0,NULL,0,pair,2)==(seen||deny),
                      "P12 two alternatives at guarded boundaries");
            }
        }
    }
    CHECK(VirtualFree(zone,0,MEM_RELEASE),"release short-tag pages");
}
static void test_masks_130(void) {
    unsigned char identities[2051];
    const void *before[2050]; void *after[2050];
    for(int i=0;i<2050;i++)before[i]=after[i]=identities+i;
    for(int n=0;n<=2048;n++){
        CHECK(fl_same_members(before+1,after+1,n),"unaligned identical vectors");
        if(n>0) {
            int idx[]={1,n,n/2+1};
            for(int j=0;j<3;j++){
                int k=idx[j];
                after[k]=identities+2050;
                CHECK(!fl_same_members(before+1,after+1,n),"differences in head, lanes and tail");
                after[k]=identities+k;
            }
        }
    }
    uint32_t values[100];
    for(unsigned i=0;i<100;i++)values[i]=i*3u+2;
    for(unsigned n=0;n<=96;n++)for(unsigned j=0;j<310;j++) {
        int contained=(j>=5 && (j-5)%3==0 && (j-5)/3<n);
        CHECK(sj_srv_tagset_has_tag(values+1,n,j)==contained,"tag membership vs scalar");
    }
}
#include "../../core/tests/spatial_p12.inc"
static void test_index_130(void) {
    test_members_p12();
    test_sparse_p12();
    fl_tag_index=1;
    test_short_tags_130();
    test_masks_130();
    enum {COLS=4,CELLS=16,NUM=37,N=NUM*CELLS};
    static _Alignas(16) uint8_t storage[N+1][0x220];
    static uint32_t words[N+1][7];
    static void *ptr[N+1];
    SjMsvcSpatialCell cells[CELLS]={0};
    SjSrvFindEntItem got[N],want[N];
    uint32_t rng=0x9611a214;
    uint32_t tag[7]={19,101,211,309,419,533,9999};
    fl_reset_tags();
    sj_srv_fe_cell_snap_invalidate();
    for(int i=0;i<CELLS;i++){
        cells[i].cx=i/COLS-2;cells[i].cz=i%COLS-2;
        cells[i].ents.begin=ptr+i*NUM;
        cells[i].ents.end=cells[i].ents.begin+NUM;
    }
    for(int j=0;j<=N;j++){
        uint8_t *ent=storage[j];ptr[j]=ent;
        *(uint32_t*)(ent+8)=10000+j;
        SjMsvcTagSet *t=(SjMsvcTagSet*)(ent+0x150);
        t->data=words[j];
        for(int k=0;k<5;k++) if(xorshift32(&rng)&1)t->data[t->count++]=tag[k];
        int c=j==N?0:j/NUM;
        *(float*)(ent+0x200)=8.f*cells[c].cx+(xorshift32(&rng)%64)*.125f;
        *(float*)(ent+0x204)=((int)(xorshift32(&rng)%17)-8)*.125f;
        *(float*)(ent+0x208)=8.f*cells[c].cz+(xorshift32(&rng)%64)*.125f;
    }
    uint32_t missing=tag[6];
    /* The cell is repacked with the same length. Even a positive must be
     * read from the live member list in the new order. */
    size_t n0=sj_srv_fe_scan_cells_raw(cells,cells+1,8,-12,0,-12,14,NULL,0,NULL,0,NULL,0,got,N);
    CHECK(n0==NUM && got[0].guid==10000,"warm initial order");
    ptr[0]=storage[1];ptr[1]=storage[0];
    size_t n1=sj_srv_fe_scan_cells_raw(cells,cells+1,8,-12,0,-12,14,NULL,0,NULL,0,NULL,0,got,N);
    CHECK(n1==NUM && got[0].guid==10001 && got[1].guid==10000,"same-length order");
    ptr[0]=storage[0];ptr[1]=storage[1];
    CHECK(fl_cell_lacks(cells,missing),"empty tag");
    CHECK(fl_cell_lacks(cells,missing),"cached empty tag");
    SjMsvcTagSet *t=(SjMsvcTagSet*)(storage[N]+0x150);
    t->data[t->count++]=missing;
    ptr[0]=storage[N];
    CHECK(!fl_cell_lacks(cells,missing),"same-length vector replacement");
    ptr[0]=storage[0];
    sj_srv_fe_cell_snap_invalidate();
    CHECK(fl_cell_lacks(cells,missing),"new epoch");
    t=(SjMsvcTagSet*)(storage[2]+0x150);
    t->data[t->count++]=missing;
    sj_srv_fe_on_add_tag(missing);
    CHECK(!fl_cell_lacks(cells,missing),"tag added after cached absence");
    CHECK(!fl_no_required_tag(cells,cells+CELLS,8,0,0,NAN,missing),"NaN radius");
    CHECK(!fl_no_required_tag(cells,cells+CELLS,8,0,0,-1,missing),"negative radius");
    CHECK(!fl_no_required_tag(cells,cells+CELLS,0,0,0,10,missing),"bad cell size");
    CHECK(!fl_no_required_tag(cells,cells+CELLS,8,0,0,1.e9f,missing),"large query delegates");
    int failed=0;
    for(int run=0;run<10000;run++){
        const int j=xorshift32(&rng)%N;
        uint8_t *ent=storage[j];
        if(run%7==0){
            SjMsvcTagSet *s=(SjMsvcTagSet*)(ent+0x150);
            s->count=0;
            sj_srv_fe_on_remove_tag();
            for(int k=0;k<7;k++) if(xorshift32(&rng)&1){
                s->data[s->count++]=tag[k];sj_srv_fe_on_add_tag(tag[k]);
            }
        }else if(run%5==0){
            float *a=(float*)(ent+0x200);
            float ox=a[0],oz=a[2];
            a[0]=8.f*cells[j/NUM].cx+(xorshift32(&rng)%64)*.125f;
            a[1]=(xorshift32(&rng)%3)*.5f;
            sj_srv_fe_on_pos_change(ox,oz,a[0],a[2],8);
        }else if(run%3==0)ent[0x20c]^=1;
        float x=((int)(xorshift32(&rng)%257)-128)*.125f;
        float z=((int)(xorshift32(&rng)%257)-128)*.125f;
        float y=((int)(xorshift32(&rng)%13)-6)*.125f;
        float r=(xorshift32(&rng)%161)*.125f;
        if(run%13==0){float *a=(float*)(ent+0x200); x=a[0];y=a[1];z=a[2];r=0;}
        uint32_t must=tag[xorshift32(&rng)%7],cant=tag[xorshift32(&rng)%7];
        uint32_t one[2]={tag[xorshift32(&rng)%7],tag[xorshift32(&rng)%7]};
        int nm=run%2,nc=(run/2)%2,no=(run/4)%3;
        size_t nw=0;
        for(int k=0;k<N;k++){
            const uint8_t *e=storage[k];
            const float *a=(const float*)(e+0x200);
            float dx=x-a[0],dy=y-a[1],dz=z-a[2],d=dx*dx+dy*dy+dz*dz;
            if(e[0x20c] || d>r*r)continue;
            const SjMsvcTagSet *s=(const SjMsvcTagSet*)(e+0x150);
            int req=!nm,deny=0,any=!no;
            for(unsigned m=0;m<s->count;m++){
                req|=s->data[m]==must;deny|=nc && s->data[m]==cant;
                any|=s->data[m]==one[0] || (no>1 && s->data[m]==one[1]);
            }
            if(req && !deny && any){want[nw].dist2=d;want[nw++].guid=k+10000;}
        }
        size_t ng=sj_srv_fe_scan_cells_raw(cells,cells+CELLS,8,x,y,z,r,&must,nm,&cant,nc,one,no,got,N);
        int eq=nw==ng && !memcmp(got,want,nw*sizeof(*got));
        if(!eq && ++failed<4)fprintf(stderr,"scan mismatch %d (%zu/%zu)\n",run,ng,nw);
        CHECK(eq,"scalar membership, distance bits and order");
        if(nw && nm)CHECK(!fl_no_required_tag(cells,cells+CELLS,8,x,z,r,must),"no false empty");
    }
    CHECK(fl_filter_excluded>0 && fl_cell_hit>0,"index exercised");
    printf("FrameLab 1.3: 10000 scalar differential queries, %d discrepancies\n",failed);
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();fl_tag_index=0;
}
