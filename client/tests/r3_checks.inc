/* Host-independent branch checks for scheduling, expiry, and safe rejection. */
static unsigned test_mesh_deletes;
static void test_mesh_delete(int n,const unsigned *ids) {
    if(n==1&&ids&&*ids)++test_mesh_deletes;
}
static void r3_offline_tests(void){
    MxApi prior=mg;
    mg.DeleteVertexArrays=mg.DeleteBuffers=test_mesh_delete;
    memset(mx_geometries,0,sizeof(mx_geometries));
    mx_used=mx_bytes=mx_hand=0;mx_next_reap=0;
    for(unsigned i=0;i<MX_GCAP;i++){
        MxGeometry *g=mx_geometries+i;
        g->source=i+1;g->vao=i+2;g->buf=i+3;g->vert=300;
        g->ordinal=i+50;g->touched=90000;
        g->revision=mx_revision(g->source);
        mx_bytes+=6000;mx_used++;
    }
    mx_geometries[2].ordinal=1;
    CHECK(mx_oldest(mx_geometries,4)==mx_geometries+2,"R2 least recently used way");
    CHECK(mx_reserve(mx_geometries+2,3000)&&mx_used==255&&test_mesh_deletes==2,"R2 saturated cache reuses slot");
    CHECK(!mx_reserve(mx_geometries+3,MX_BYTES+1)&&mx_used==255,"R2 cannot exceed budget");
    mx_uploaded(1);
    mx_geometries[1].touched=30000;
    mx_geometries[3].touched=30001;
    mx_reap(90000);
    CHECK(!mx_geometries[0].vao&&!mx_geometries[1].vao&&mx_geometries[3].vao,"R2 upload and exact idle limit");
    CHECK(mx_used==253&&mx_bytes==253*6000&&test_mesh_deletes==6,"R2 memory accounting");
    CHECK(mx_reserve(mx_geometries,MX_BYTES)&&!mx_used&&!mx_bytes,"R2 byte limit uses global replacement");
    CHECK(test_mesh_deletes==512,"R2 release each pair once");
    mg=prior;mx_hand=0;mx_next_reap=0;
    memset(mx_stats,0,sizeof(mx_stats));memset(mx_revisions,0,sizeof(mx_revisions));

    R3Renderer *r=(R3Renderer*)calloc(1,sizeof(R3Renderer));
    CHECK(r!=NULL,"R3 scratch allocation");if(!r)return;
    unsigned pages=0;
    CHECK(r3_page(&r->q,11,&pages,2)==0&&r3_page(&r->q,11,&pages,2)==0&&pages==1,"reuse page");
    CHECK(r3_page(&r->q,12,&pages,2)==1&&r3_page(&r->q,13,&pages,2)<0&&pages==2,"texture capacity stops before overflow");
    R3Program s={0};
    CHECK(r3_zero_colour(&s),"fully empty colour");
    s.value[R3_COLOUR][7]=.001f;
    CHECK(!r3_zero_colour(&s),"partial alpha retained");
    s.value[R3_COLOUR][7]=0;s.value[R3_PARAMS][0]=.75f;
    CHECK(!r3_zero_colour(&s),"alpha cutout kept");
    s.value[R3_PARAMS][0]=0;s.value[R3_PARAMS][2]=1;
    CHECK(!r3_zero_colour(&s),"alpha-only pass kept");
    s.value[R3_PARAMS][2]=0;s.bloom=1;
    CHECK(!r3_zero_colour(&s),"bloom kept");
    s.bloom=0;r->q.mats=R3_MATS;
    CHECK(r3_mat(&r->q,&s)==0,"duplicate material at capacity");
    s.value[R3_COLOUR][8]=1;
    CHECK(r3_mat(&r->q,&s)==-1,"new tint starts new batch");
    for(unsigned j=0;j<4;j++){
        R3Stream *st=r->sources+j;
        *st=(R3Stream){j+1,80,2000+j,50+j,(unsigned char*)calloc(80,1)};
        r->used+=80;
    }
    r->clock_ms=62001;
    r3_reap(r);
    CHECK(r->used==160&&!r->sources[0].bytes&&!r->sources[1].bytes&&r->sources[2].bytes,"R3 idle memory reclaimed");
    CHECK(!r3_room(r,r->sources+3,4*1024*1024+1)&&r->used==160,"oversized source leaves previous entry intact");
    r3_release_sources(r);CHECK(!r->used,"R3 world reset releases inputs");
    R3Stream *a=r3_bucket(r,42);
    *a=(R3Stream){42,80,0,0,(unsigned char*)malloc(80)};r->used=80;
    r3_invalidate(r,42);
    CHECK(!a->id&&!r->used,"R3 deleted name can be reused without stale data");
    free(r);

    float src[4][4]={{0,0,0,0},{1,0,0,2},{2,0,0,4},{3,0,0,6}};
    R3Vertex out[6];
    uint16_t tag[]={7,16,2,3};unsigned n=0;
    CHECK(r3_unpack(out,(unsigned char*)src,4,NULL,0,6,1,1,tag,&n)&&n==8,"skinned strip");
    unsigned order[]={0,1,2,2,1,3};
    for(int i=0;i<6;i++){
        CHECK(out[i].xyuv[0]==(float)order[i],"triangle winding");
        CHECK(!memcmp(tag,out[i].key,8),"palette/material/atlas tagged");
    }
    uint16_t indices[]={0,3,1};
    CHECK(r3_unpack(out,(unsigned char*)src,4,(unsigned char*)indices,2,3,0,1,tag,&n)&&out[1].xyuv[0]==3,"index order preserved");
    indices[1]=4;
    CHECK(!r3_unpack(out,(unsigned char*)src,4,(unsigned char*)indices,2,3,0,1,tag,&n),"index beyond VBO");
    indices[1]=65535;
    CHECK(!r3_unpack(out,(unsigned char*)src,4,(unsigned char*)indices,2,3,0,1,tag,&n),"restart marker rejected");
    src[1][3]=64;
    CHECK(!r3_unpack(out,(unsigned char*)src,4,NULL,0,3,0,1,tag,&n),"out-of-range bone");
    src[1][3]=NAN;
    CHECK(!r3_unpack(out,(unsigned char*)src,4,NULL,0,3,0,1,tag,&n),"non-finite bone");
    CHECK(!r3_layout("#ifdef SKINNED\n// custom",0,0,0),"custom shader preserved");
    memset(r3_counters,0,sizeof(r3_counters));
}
