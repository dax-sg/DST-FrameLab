/* Seven independent bindings per list, six stable by default. */
enum { FLR_N=7, FLR_B=5 };
typedef struct FlRenderFixture {
    uint8_t stage[0x58], vec[16], table[0x8398];
    uint8_t def[FLR_N][0x48], bind[FLR_N][24];
    uint8_t stacks[FLR_N*0x90],nodes[FLR_N][16];
    uint8_t *bucket[FLR_B+1];
    uint32_t indices[FLR_N];
    float value[FLR_N][16];
} FlRenderFixture;
#define FLR_PTR(at,ptr) do { const void *flptr_=(ptr); memcpy((at),&flptr_,sizeof(flptr_)); } while(0)
#define FLR_U32(at,x) do { uint32_t flnum_=(x); memcpy((at),&flnum_,4); } while(0)
static void flr_init(FlRenderFixture *f,int collision) {
    memset(f,0,sizeof(*f));
    FLR_PTR(f->stage+0x40,f->indices);
    FLR_PTR(f->stage+0x48,f->indices+FLR_N);
    FLR_PTR(f->vec+8,f->def);
    FLR_PTR(f->table+0x8010,f->bucket);
    FLR_U32(f->table+0x8018,FLR_B);
    FLR_PTR(f->table+0x8388,f->stacks);
    FLR_PTR(f->table+0x8390,f->stacks+sizeof(f->stacks));
    for(int k=0;k<FLR_N;k++){
        f->indices[k]=k;
        uint32_t h=121+(uint32_t)k*97;
        if(k==FLR_N-1 && collision) {
            h=2048;
            while(fl_hint_for(&fl_render_hints,h)!=fl_hint_for(&fl_render_hints,121))++h;
        }
        FLR_U32(f->def[k],20);
        FLR_PTR(f->def[k]+0x30,f->bind[k]);
        FLR_PTR(f->def[k]+0x38,f->bind[k]+24);
        FLR_U32(f->bind[k],h);
        FLR_U32(f->bind[k]+0x14,k+32);
        FLR_U32(f->nodes[k],h);
        FLR_U32(f->nodes[k]+4,k);
        FLR_PTR(f->nodes[k]+8,f->bucket[h%FLR_B]);
        f->bucket[h%FLR_B]=f->nodes[k];
        uint8_t *st=f->stacks+k*0x90;
        FLR_U32(st+0x88,1);
        FLR_U32(st+8,1);
        FLR_PTR(st+16,f->value[k]);
        for(int j=0;j<16;j++)f->value[k][j]=(float)(j+k*127);
    }
}
static void flr_reset(int fast) {
    fl_context.process.render_fast=fast;
    ++fl_render_epoch;
    fl_render_boundary();
}
static inline void flr_change(FlRenderFixture *f,uint32_t n) {
    uint32_t k=n%FLR_N;
    FLR_U32(f->stacks+k*0x90+8,n+2);
    if(n%5!=0)f->value[k][n%16]=(float)(n+3);
}
static void flr_apply(FlRenderFixture *f,uint32_t program,const void *shader) {
    if(fl_context.process.render_fast && fl_material_stage(shader,program,f->stage,NULL,f->vec,f->table,NULL))return;
    sj_apply_uniform_list_opt(shader,program,f->stage,f->vec,f->table,NULL);
}
#ifndef FL_RENDER_BENCH
typedef struct FlRenderRecord { int location,count,transpose; float data[16]; } FlRenderRecord;
typedef struct FlRenderLog { int n; FlRenderRecord event[FLR_N+2]; } FlRenderLog;
static FlRenderLog *flr_log;
static void flr_mock(int loc,int count,uint8_t transpose,const float *data){
    if(flr_log->n>=FLR_N+2){CHECK(0,"too many GL calls");return;}
    FlRenderRecord *r=flr_log->event+flr_log->n++;
    r->location=loc;r->count=count;r->transpose=transpose;
    if(data)memcpy(r->data,data,64);
}
static void flr_other(void *a,void *b,void *c,void *d){
    (void)a;(void)b;(void)c;(void)d;
    flr_mock(-27,0,0,NULL);
}
static void test_render_stream(void) {
    static FlRenderFixture states[2];
    enum { FRAMES=1024 };
    static FlRenderLog reference[FRAMES];
    gl_uniform_mat_fv_fn mat=flr_mock,*saved=g_iat_glUniformMatrix4fv;
    apply_uniform_list_fn saved_orig=g_orig_apply_uniform_list;
    int saved_fast=fl_context.process.render_fast;
    g_iat_glUniformMatrix4fv=&mat;
    g_orig_apply_uniform_list=flr_other;
    int sent=0,other=0;
    for(int collide=0;collide<2;collide++) {
        memset(reference,0,sizeof(reference));
        for(int fast=0;fast<2;fast++){
            flr_reset(fast);
            for(int k=0;k<2;k++)flr_init(&states[k],collide);
            for(int n=0;n<FRAMES;n++){
                FlRenderLog observed={0};
                flr_log=fast?&observed:&reference[n];
                FlRenderFixture *f=&states[(n/113)%2];
                flr_change(f,n);
                if(n%17==5)FLR_U32(f->bind[n%FLR_N]+16,0xffffffffu);
                if(n%23==11)FLR_U32(f->stacks+(n%FLR_N)*0x90+8,n+1);
                if(n%43==31)FLR_U32(f->stacks+0x88,0);
                if(n%37==4)FLR_U32(f->table+0x8018,0);
                if(n%67==29)FLR_U32(f->def[n%FLR_N],71);
                if(n%53==7){
                    uint8_t *st=f->stacks+0x90;
                    FLR_U32(st+0x88,2);
                    FLR_U32(st+24,n+10000);
                    FLR_PTR(st+32,f->value[4]);
                }
                if(n%139==74)flr_reset(fast);
                flr_apply(f,1+(n/13)%5,&states[(n/17)%2]);
                FLR_U32(f->stacks+0x88,1);
                FLR_U32(f->stacks+0x90+0x88,1);
                FLR_U32(f->table+0x8018,FLR_B);
                FLR_U32(f->def[n%FLR_N],20);
                if(fast) {
                    CHECK(!memcmp(&reference[n],&observed,sizeof(observed)),"entire GL sequence and bytes match");
                    for(int t=0;t<observed.n;t++)
                        if(observed.event[t].location==-27)other++;else sent++;
                }
            }
        }
    }
    CHECK(sent>=1200 && other>40,"nontrivial GL calls and original fallbacks");
    printf("GL output equivalence: %d lists, %d matrix calls, %d fallbacks\n",FRAMES*2,sent,other);
    flr_log=NULL;
    g_iat_glUniformMatrix4fv=saved;
    g_orig_apply_uniform_list=saved_orig;
    flr_reset(saved_fast);
}
#endif
#undef FLR_U32
#undef FLR_PTR
