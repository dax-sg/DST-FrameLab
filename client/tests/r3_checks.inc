/* Host-independent branch checks for scheduling, expiry, and safe rejection. */
static unsigned test_mesh_deletes;
static void test_mesh_delete(int n,const unsigned *ids) {
    if(n==1&&ids&&*ids)++test_mesh_deletes;
}
static int r3_compare_time(const void *a,const void *b){
    unsigned x=*(const unsigned*)a,y=*(const unsigned*)b;
    return (x>y)-(x<y);
}
static void r3_window_test(void){
    R3Renderer *state=calloc(1,sizeof(*state));
    CHECK(state!=NULL,"test state");
    if(!state)return;
    unsigned seed=78331,expected[R3_FRAMES];
    for(int k=0;k<4096;++k){
        seed=seed*1664525u+1013904223u;
        unsigned val=k%17==0?UINT32_MAX:k%3==0?17:seed%45000;
        r3_push_interval(state,val);
        unsigned n=state->sample_count;
        memcpy(expected,state->frame_samples,n*sizeof(unsigned));
        qsort(expected,n,sizeof(unsigned),r3_compare_time);
        CHECK(!memcmp(state->ordered_samples,expected,n*sizeof(unsigned)),"exact rolling frame intervals");
        if(!(state->sample_at%8)){
            CHECK(r3_counters[R3_P50]==expected[(n-1)/2]&&r3_counters[R3_P95]==expected[(95*n+99)/100-1],"exact frame percentiles");
        }
        if(k==2345)state->sample_count=state->sample_at=0;
    }
    static const unsigned rates[]={30,60,90,120,144,165,200,240};
    for(unsigned i=0;i<sizeof(rates)/sizeof(*rates);i++){
        r3_forget_intervals(state);
        const unsigned rate=rates[i];
        for(unsigned k=0;k<240;++k)
            r3_push_interval(state,((k+1)*1000000/rate)-(k*1000000/rate));
        CHECK(r3_query(914)==120&&r3_query(910)==(1000000+rate-1)/rate,"P99 at target");
        CHECK(fabs(r3_query(911)-rate*1000)<1.1,"present rate millihertz");
    }
    double h=r3_query(912);
    for(int i=0;i<8;i++)r3_push_interval(state,i==5?50000:49999);
    CHECK(r3_query(912)==h+1&&r3_query(913)==50000,"50 ms boundary");
    r3_forget_intervals(state);
    CHECK(!r3_query(911)&&!r3_query(914)&&!r3_query(910),"no stale stats");
    R3Life test={.pending=1};
    for(int k=1;k<=3;k++)CHECK(!r3_stable_context(&test,state,state->frame_samples+k)&&!state->failed,"unstable");
    CHECK(!r3_stable_context(&test,state,state)&&state->failed==-6,"recovery cap");
    state->failed=0;r3_status(1);
    unsigned char *block=malloc(64);
    CHECK(block!=NULL,"ES2 capture");
    if(block){
        state->used=64;state->sources[27].bytes=block;state->sources[27].size=64;
        state->epoch=80;state->access=20;state->context=(void*)state;
        r3_pause(state);
        CHECK(state->sources[27].bytes==block&&state->used==64&&state->epoch==80&&state->capture_context==state,"in-place retention");
        r3_cleanup(state,0);
        CHECK(!state->used&&!state->sources[27].bytes,"release retained ES2 capture");
    }
    free(state);
}
static void r3_offline_tests(void){
    r3_window_test();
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
        *st=(R3Stream){j+1,80,0,2000+j,50+j,(unsigned char*)calloc(80,1)};
        r->used+=80;
    }
    r->clock_ms=62001;
    r3_reap(r);
    CHECK(r->used==160&&!r->sources[0].bytes&&!r->sources[1].bytes&&r->sources[2].bytes,"R3 idle memory reclaimed");
    CHECK(!r3_room(r,r->sources+3,4*1024*1024+1)&&r->used==160,"oversized source leaves previous entry intact");
    r3_release_sources(r);CHECK(!r->used,"R3 world reset releases inputs");
    R3Stream *a=r3_bucket(r,42);
    *a=(R3Stream){42,80,0,0,0,(unsigned char*)malloc(80)};r->used=80;
    r3_invalidate(r,42);
    CHECK(!a->id&&!r->used,"R3 deleted name can be reused without stale data");
    {
        unsigned char raw[192],decoded[192];
        for(unsigned j=0;j<sizeof(raw);++j)raw[j]=(unsigned char)(j^0xab);
        for(unsigned k=0;k<192;k+=96){
            memcpy(raw+k+48,raw+k+16,16);
            memcpy(raw+k+80,raw+k+32,16);
        }
        CHECK(!fl_quad_exact(NULL,0)&&!fl_quad_exact(raw,191),"P12 reject partial quads");
        r->es2=1;
        r3_es2_capture(r,588,192,raw,0x88e4,R3_ARRAY);
        R3Stream *v=r3_source(r,588);
        CHECK(v&&v->quads&&v->size==192&&r->used==128,"P12 compact XYUV accounting");
        if(v&&v->bytes){
            for(unsigned start=0;start<=192;start++)for(unsigned end=start;end<=192;end++) {
                r3_read_range(decoded,v,start,end-start);
                CHECK(!memcmp(decoded,raw+start,end-start),"P12 every byte range including index rebind");
            }
            R3Stream original={1,sizeof(raw),0,0,0,raw};
            R3Vertex x[12],y[12];
            unsigned nx,ny;
            uint16_t palette[]={7,11,13,17};
            unsigned char idx[]={3,11,5,2,4,3,8};
            for(unsigned start=0;start<177;start++){
                unsigned count=(192-start)/16;
                CHECK(r3_unpack(x,&original,start,NULL,0,count,0,0,palette,&nx) &&
                      r3_unpack(y,v,start,NULL,0,count,0,0,palette,&ny) &&
                      nx==ny&&!memcmp(x,y,sizeof(R3Vertex)*count),"P12 all vertex offsets");
            }
            CHECK(r3_unpack(x,&original,0,idx,1,7,0,0,palette,&nx) &&
                  r3_unpack(y,v,0,idx,1,7,0,0,palette,&ny) &&
                  !memcmp(x,y,sizeof(R3Vertex)*7),"P12 packed indexed order");
            CHECK(!r3_unpack(y,v,1,idx,1,7,0,0,palette,&ny),"P12 packed indexed bounds");
        }
        r3_invalidate(r,588);
        CHECK(!r->used,"P12 compact bytes on delete");
        raw[191]^=1;
        r3_es2_capture(r,588,192,raw,0x88e4,R3_ARRAY);
        v=r3_source(r,588);
        CHECK(v&&!v->quads&&r->used==192&&!memcmp(v->bytes,raw,192),"P12 one bit difference preserves original data");
        r3_invalidate(r,588);
        raw[191]^=1;
        r3_es2_capture(r,588,192,raw,0x88e4,R3_INDEX);
        v=r3_source(r,588);
        CHECK(v&&!v->quads&&r->used==192,"P12 index upload stays raw");
        r3_release_sources(r);
        CHECK(!r->used,"P12 compact context cleanup");
    }
    free(r);

    float src[4][4]={{0,0,0,0},{1,0,0,2},{2,0,0,4},{3,0,0,6}};
    R3Stream input={1,sizeof(src),0,0,0,(unsigned char*)src};
    R3Vertex out[6];
    uint16_t tag[]={7,16,2,3};unsigned n=0;
    CHECK(r3_unpack(out,&input,0,NULL,0,6,1,1,tag,&n)&&n==8,"skinned strip");
    unsigned order[]={0,1,2,2,1,3};
    for(int i=0;i<6;i++){
        CHECK(out[i].xyuv[0]==(float)order[i],"triangle winding");
        CHECK(!memcmp(tag,out[i].key,8),"palette/material/atlas tagged");
    }
    uint16_t indices[]={0,3,1};
    CHECK(r3_unpack(out,&input,0,(unsigned char*)indices,2,3,0,1,tag,&n)&&out[1].xyuv[0]==3,"index order preserved");
    indices[1]=4;
    CHECK(!r3_unpack(out,&input,0,(unsigned char*)indices,2,3,0,1,tag,&n),"index beyond VBO");
    indices[1]=65535;
    CHECK(!r3_unpack(out,&input,0,(unsigned char*)indices,2,3,0,1,tag,&n),"restart marker rejected");
    src[1][3]=64;
    CHECK(!r3_unpack(out,&input,0,NULL,0,3,0,1,tag,&n),"out-of-range bone");
    src[1][3]=NAN;
    CHECK(!r3_unpack(out,&input,0,NULL,0,3,0,1,tag,&n),"non-finite bone");
    CHECK(!r3_layout("#ifdef SKINNED\n// custom",0,0,0),"custom shader preserved");
    memset(r3_counters,0,sizeof(r3_counters));
}
