/* Synthetic records only. No private rendering resources are needed. */
static void mx_offline_tests(void) {
    uint8_t wrap[32]={0},head[176]={0},node[176]={0};
    *(uintptr_t*)(wrap+8)=(uintptr_t)head;
    *(uintptr_t*)(wrap+16)=1;
    *(uintptr_t*)(head+8)=(uintptr_t)node;
    *(uintptr_t*)(node+0)=(uintptr_t)head;
    *(uintptr_t*)(node+16)=(uintptr_t)head;
    *(uint32_t*)(node+24)=42;
    for(unsigned x=0;x<256;x++){
        node[40]=(uint8_t)x;
        CHECK(mx_flags((uintptr_t)wrap,42)==x,"mesh override flags");
        CHECK(mx_flags((uintptr_t)wrap,41)==0,"mesh lower symbol");
        CHECK(mx_flags((uintptr_t)wrap,43)==0,"mesh higher symbol");
    }
    *(uintptr_t*)(node+16)=(uintptr_t)node;
    CHECK(mx_flags((uintptr_t)wrap,43)==0x100,"bounded traversal");
    uint8_t frame[40]={0},el[48]={0},sort_data[32],hidden[24]={0},followers[32]={0};
    uint8_t build[200]={0},layers[16]={0};
    memset(sort_data,255,sizeof(sort_data));
    *(uintptr_t*)(wrap+16)=0;
    *(uintptr_t*)(frame+24)=(uintptr_t)el;
    *(uint32_t*)el=19;
    *(uint32_t*)layers=19;
    *(uintptr_t*)(hidden+8)=(uintptr_t)layers;
    *(uintptr_t*)(hidden+16)=(uintptr_t)(layers+16);
    MxBatch b={0};
#define MESH_LIST(n) mx_list(&b,frame,n,(uintptr_t)sort_data,(uintptr_t)hidden,(uintptr_t)wrap,(uintptr_t)followers,(uintptr_t)build)
    CHECK(MESH_LIST(0)==1,"mesh zero length");
    CHECK(MESH_LIST(MX_MAX+1)==1,"mesh oversized");
    CHECK(!MESH_LIST(1) && b.m==0 && b.skip==1,"mesh hidden layer");
    *(uintptr_t*)(followers+16)=1;
    CHECK(MESH_LIST(1)==3,"mesh with child");
    *(uintptr_t*)(followers+16)=0;
    sort_data[0]=0;
    CHECK(MESH_LIST(1)==2,"mesh reorder");
    sort_data[0]=255;
    *(uintptr_t*)(hidden+16)=(uintptr_t)(layers+8);
    CHECK(MESH_LIST(1)==4,"mesh invalid visibility list");
#undef MESH_LIST
    b.nv=1218;b.suml=1177939469u;b.sums=2725865511u;b.m=78;
    CHECK(mx_select(&b,80,1),"mesh supported layout");
    CHECK(!mx_select(&b,80,0),"mesh disabled");
    b.suml++;
    CHECK(!mx_select(&b,80,1),"mesh changed layer set");
    b.suml--;b.sums++;
    CHECK(!mx_select(&b,80,1),"mesh changed symbol set");
    b.sums--;b.nv++;
    CHECK(!mx_select(&b,80,1),"mesh changed vertex count");
    b.nv--;b.m=11;
    CHECK(!mx_select(&b,80,1),"mesh below threshold");
    uint32_t seed=0x4125beefu;
    for(unsigned i=0;i<4096;i++){
        float m[16],ref[16],w[16],p[16],d[3],t[16],comp[16];
        for(int k=0;k<16;k++){
            w[k]=(int32_t)xorshift32(&seed)*0x1p-27f;
            p[k]=(int32_t)xorshift32(&seed)*0x1p-30f;
        }
        for(int k=0;k<3;k++)d[k]=(int32_t)xorshift32(&seed)*0x1p-30f;
        for(int k=0;k<6;k++)*(uint16_t*)(el+36+k*2)=(uint16_t)xorshift32(&seed);
        const float *par=i&1?p:NULL,*delta=i&2?d:NULL;
        fl_pose_calculate(t,el,par,delta);sj_srv_mat4_mul(m,w,t);
        for(unsigned k=0;k<16;k++)ref[(k%4)*4+k/4]=m[k];
        mx_make_matrix(comp,el,(uintptr_t)w,(uintptr_t)par,(uintptr_t)delta);
        CHECK(!memcmp(comp,ref,64),"mesh matrix ordering");
    }
}