/* Standalone Windows CPU benchmark. Does not create any graphics device. */
#define FL_UNIT 1
#define FL_RENDER_BENCH 1
#include "../src/framelab.c"
#include "render_fixture.inc"
static volatile uint32_t stream;
static void fake_gl(int32_t loc,int32_t count,uint8_t transpose,const float *data) {
    stream=stream*33u+(uint32_t)loc+(uint32_t)count+transpose+(uint32_t)data[loc%16];
}
static LONGLONG qpc(void) { LARGE_INTEGER ts;QueryPerformanceCounter(&ts);return ts.QuadPart; }
static double run_gl(int fast,int n,int collision,double ns) {
    static FlRenderFixture f;
    flr_reset(fast);
    flr_init(&f,collision);
    stream=3;
    LONGLONG start=qpc();
    for(int i=0;i<n;i++) {
        flr_change(&f,i);
        flr_apply(&f,17,&f);
    }
    LONGLONG end=qpc();
    return (double)(end-start)*ns/n;
}
static double run_bounds(int fast,int n,double ns) {
    static const float p[16]={.7f,0,.7f,2,0,.45f,-.9f,1,0,0,0,0,.0004f,.0005f,.0001f,5};
    flr_reset(fast);
    stream=3;
    LONGLONG start=qpc();
    for(int i=0;i<n;i++) {
        float k=(float)(i%700);
        SjBloomRect b;
        int ok=sj_bloom_project_aabb(p,k,-k,k+2,k+5,3-k,k+3,&b);
        uint32_t x[4];
        memcpy(x,&b,sizeof(x));
        stream=stream*33u+x[0]+x[1]+x[2]+x[3]+ok;
    }
    LONGLONG end=qpc();
    return (double)(end-start)*ns/n;
}
int main(void) {
    gl_uniform_mat_fv_fn mock=fake_gl;
    g_iat_glUniformMatrix4fv=&mock;
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    double ns=1.e9/f.QuadPart;
    puts("work,repeat,calls,legacy_ns,fast_ns,checksum");
    for(int k=0;k<3;k++) {
        for(int repeat=-1;repeat<11;repeat++){
            double result[2];
            uint32_t check[2];
            int n=repeat<0?120000:900000;
            for(int j=0;j<2;j++){
                int fast=(j+repeat+1)&1;
                result[fast]=k==2?run_bounds(fast,n,ns):run_gl(fast,n,k,ns);
                check[fast]=stream;
            }
            if(check[0]!=check[1])return 3;
            if(repeat>=0)printf("%s,%d,%d,%.6f,%.6f,%u\n",k==0?"uniform":k==1?"collision":"bounds",
                              repeat,n,result[0],result[1],check[0]);
        }
    }
    return 0;
}
