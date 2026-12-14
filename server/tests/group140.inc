/* Verify all 32 bitset words including 1-element tails and full capacity.
 * The oracle here does not use the bitsets or the presence cache. */
static void test_groups_140(void){
    static _Alignas(16) uint8_t mem[2051][0x230];
    static uint32_t tags[2051][4];
    static void *v[2051];
    static SjSrvFindEntItem got[2052],target[2052];
    SjMsvcSpatialCell cell={0};
    const uint32_t id=17182u,need[]={id,74744u},cant=1234567u;
    uint32_t same=id+1,collision=id+2;
    while((fl_presence_slot(same)&(FL_TAG_STRIDE-1))!=(fl_presence_slot(id)&(FL_TAG_STRIDE-1)))++same;
    while(fl_presence_slot(collision)!=fl_presence_slot(id))++collision;
    for(int i=0;i<2051;i++) {
        v[i]=mem[i];
        *(uint32_t*)(mem[i]+8)=4000u+i;
        float *pt=(float*)(mem[i]+0x200);
        pt[0]=i%8;pt[1]=(i%4)*.25f;pt[2]=(i%64)*.125f;
        SjMsvcTagSet *t=(SjMsvcTagSet*)(mem[i]+0x150);
        t->data=tags[i];t->count=2;
        t->data[0]=i%3==0?id:(i%3==1?same:collision);
        if(i%5==4)t->data[0]=31944999;
        t->data[1]=need[1];
        if(i%7==0)t->data[t->count++]=cant;
    }
    unsigned lengths[]={23,24,31,63,64,65,127,128,129,511,512,513,1023,1024,1025,2047,2048,2049};
    fl_reset_tags();fl_tag_index=1;fl_groups_enabled=1;
    cell.ents.begin=v;
    uint64_t start=fl_group_uses;
    for(unsigned k=0;k<sizeof(lengths)/sizeof(*lengths);k++){
        unsigned n=lengths[k];
        cell.ents.end=v+n;
        sj_srv_fe_cell_snap_invalidate();
        uint64_t before=fl_group_uses;
        for(unsigned rep=0;rep<13;rep++){
            if(rep==1){void *p=v[0];v[0]=v[n-1];v[n-1]=p;}
            if(rep==2)v[2]=mem[2050];
            if(rep==3){sj_srv_fe_cell_snap_invalidate();v[2]=mem[2];}
            if(rep==4)mem[6][0x20c]=1;
            if(rep==5){
                mem[6][0x20c]=0;
                tags[1][0]=id;
                sj_srv_fe_on_add_tag(id);
            }
            if(rep==6)for(unsigned j=0;j<80;j++)sj_srv_fe_on_add_tag(733u*j);
            if(rep==7){tags[1][0]=same;sj_srv_fe_on_remove_tag();}
            if(rep==8){fl_reset_tags();sj_srv_fe_cell_snap_invalidate();}
            if(rep==9) {
                float *pos=(float*)(mem[3]+0x200);
                pos[0]=pos[0]==3.f?7.f:3.f;
                sj_srv_fe_on_pos_change(3,0,7,0,8);
            }
            if(rep==10){fl_groups_enabled=0;fl_reset_tags();}
            if(rep==11)fl_groups_enabled=1;
            if(rep==12)sj_srv_fe_cell_snap_invalidate();
            size_t len=0;
            for(unsigned i=0;i<n;i++) {
                const uint8_t *e=v[i];
                const SjMsvcTagSet *t=(const SjMsvcTagSet*)(e+0x150);
                if(e[0x20c] || t->data[0]!=id || t->count!=2)continue;
                const float *x=(const float*)(e+0x200);
                float dx=4.f-x[0],dy=-x[1],dz=4.f-x[2];
                target[len].guid=*(const uint32_t*)(e+8);
                target[len++].dist2=dx*dx+dy*dy+dz*dz;
            }
            size_t cap=rep==9?0u:rep==7?5u:2050u;
            got[cap].guid=7191;
            size_t total=sj_srv_fe_scan_cells_raw(&cell,&cell+1,8,4,0,4,12,need,2,&cant,1,NULL,0,got,cap);
            CHECK(total==len && got[cap].guid==7191 && !memcmp(got,target,(len<cap?len:cap)*sizeof(*got)),
                  "group search exact length order bound distance");
        }
        CHECK((fl_group_uses>before)==(n>=24u && n<=2048u),"only supported group sizes");
        for(unsigned i=0;i<n;i++)v[i]=mem[i];
    }
    CHECK(fl_group_uses>start && fl_not_selected>0 && fl_candidates>fl_not_selected,"group coverage");
    sj_srv_fe_cell_snap_invalidate();fl_reset_tags();fl_tag_index=0;
}

