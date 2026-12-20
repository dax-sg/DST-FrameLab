/* Single application-level draw. Use the engine's existing state management,
   owned material slots and texture bindings. Preserve its indexed buffer.
   No global GL entry point is replaced. */
typedef struct MxOps {
    void (*vec)(void*,unsigned,unsigned,const void*);
    void (*matrix)(void*,unsigned,const void*);
    const void *(*colour)(void*);
    void (*material)(void*,void*,int,int);
    void (*buffer)(void*,unsigned);
    void (*commit)(void*);
    void *(*shader)(void*,unsigned);
    void (*pop)(void*,unsigned);
} MxOps;
static MxOps mo;
static int mx_can_single;
static int mx_init_single(void){
    if(!g_opt_exe_base)return 0;
#if FL_GAME_BUILD == 765779
#include "../../profiles/765779/mesh_single_1.inc"
#elif FL_GAME_BUILD == 768513
#include "../../profiles/768513/mesh_single_1.inc"
#else
#include "../../profiles/768736/mesh_single_1.inc"
#endif
    return 1;
}
static int mx_single(const MxBatch *batch,void *renderer,uintptr_t a3,uintptr_t a8,uintptr_t a9,
                uintptr_t a10,uintptr_t a13,uintptr_t a14,uintptr_t a16,uintptr_t a17){
    if(mx_can_single<0||!a3||!a16||!MX_A(renderer,0)||!MX_A(renderer,0x188)||!MX_A(renderer,0x1b8))return 0;
    float local[16],raw[16];
    fl_pose_calculate(local,batch->v[0].el,(const float*)a13,(const float*)a14);
    sj_srv_mat4_mul(raw,(const float*)a10,local);
    mo.vec(renderer,11,3,(const void*)a3);
    mo.matrix(renderer,0,mo.colour((void*)a16));
    if(MX_A(a9,0)!=a8){
        *(uintptr_t*)a9=a8;
        mo.material((void*)a8,renderer,!(a17&255u),(a17&255u)?0:2);
    }
    mo.buffer(renderer,MX_U(a8,128));
    typedef void (*BeforeDraw)(void*,const float*,unsigned,unsigned);
    BeforeDraw begin=(BeforeDraw)MX_A(MX_A(renderer,0),16);
    begin(renderer,raw,batch->v[0].offset,batch->v[0].length);
    mo.matrix(renderer,7,raw);
    mo.commit(renderer);
    void *shader=mo.shader((void*)MX_A(renderer,0x1b8),MX_U(renderer,44));
    int ok=0;
    if(shader&&MX_A(shader,0)){
        typedef void (*Apply)(void*,void*,void*);
        Apply apply=(Apply)MX_A(MX_A(shader,0),16);
        mx_state.program=mx_state.seen=0;
        mx_state.want=1;
        apply(shader,(void*)MX_A(renderer,0x188),(uint8_t*)renderer+16);
        mx_state.want=0;
        ok=mx_emit(batch,a8,a10,a13,a14,raw);
    }
    mo.pop(renderer,7);
    mo.pop(renderer,0);
    mo.pop(renderer,11);
    return ok;
}