static struct {
    MxUniforms values;
    unsigned program,seen;
    int want;
} mx_state;
static int mx_fullstop,mx_ready;
/* A graphics context owns its objects. A later world must start with empty
   geometry slots. Schedule invalidation from Lua, perform it only on the
   original render thread with its original EGL context current. */
typedef void *(*MxCurrent)(void);
static MxCurrent mx_context_fn;
static void *mx_context;
static DWORD mx_tid;
static unsigned mx_epoch,mx_last_epoch,mx_active_program;
/* Run only from the graphics thread with its original context current. */
static void mx_on_present(void){
    if(!mx_ready||mx_fullstop||!mx_used||mx_tid!=GetCurrentThreadId()||
       !mx_context_fn||mx_context_fn()!=mx_context)return;
    mx_reap(GetTickCount64());
}
static int mx_state_code;
static MxCurrent mx_current_egl(void) {
    const wchar_t *names[]={L"ds_libEGL.dll",L"libEGL.dll"};
    for(unsigned k=0;k<2;k++){
        HMODULE egl=GetModuleHandleW(names[k]);
        if(!egl)continue;
        MxCurrent fn=(MxCurrent)(void*)GetProcAddress(egl,"eglGetCurrentContext");
        if(fn&&fn())return fn;
    }
    return NULL;
}
static inline void mx_status(int code){__atomic_store_n(&mx_state_code,code,__ATOMIC_RELAXED);}
static int mx_session(void){
    if(mx_fullstop)return 0;
    if(!mx_ready){
        mx_context_fn=mx_current_egl();
        if(!mx_context_fn||!mx_import()){mx_status(-2);mx_fullstop=1;return 0;}
        mx_context=mx_context_fn();
        mx_tid=GetCurrentThreadId();
        mx_last_epoch=__atomic_load_n(&mx_epoch,__ATOMIC_ACQUIRE);
        mx_ready=1;
        mx_status(1);
    }
    if(mx_tid!=GetCurrentThreadId() || mx_context_fn()!=mx_context){
        mx_status(-3);mx_fullstop=1;return 0;
    }
    unsigned e=__atomic_load_n(&mx_epoch,__ATOMIC_ACQUIRE);
    if(e!=mx_last_epoch){
        if(mx_shader.program){
            if(!mg.IsProgram(mx_shader.program)||mg.GetUniformLocation(mx_shader.program,"objectToWorld[0]")!=mx_shader.loc[2]){
                mx_status(-4);mx_fullstop=1;return 0;
            }
            for(unsigned i=0;i<MX_GCAP;i++){
                MxGeometry *g=mx_geometries+i;
                if(g->vao)mg.DeleteVertexArrays(1,&g->vao);
                if(g->buf)mg.DeleteBuffers(1,&g->buf);
            }
            mg.DeleteProgram(mx_shader.program);
        }
        __atomic_store_n(&mx_active_program,0,__ATOMIC_RELEASE);
        memset(&mx_shader,0,sizeof(mx_shader));
        memset(mx_geometries,0,sizeof(mx_geometries));
        mx_used=mx_bytes=0;
        mx_last_epoch=e;
        mx_status(1);
    }
    return 1;
}
static void mx_get_material(unsigned p,const void *shader,const void *defs){
    mx_state.seen++;
    mx_state.program=mx_collect_ten(&mx_state.values,shader,defs,p)==1023?p:0;
}
static inline void mx_make_matrix(float *dest,const uint8_t *element,uintptr_t world,uintptr_t parent,uintptr_t delta) {
    float pose[16];
    fl_pose_calculate(pose,element,(const float*)parent,(const float*)delta);
    sj_srv_mat4_mul(dest,(const float*)world,pose);
    mx_trans(dest);
}
static int mx_emit(const MxBatch *b,uintptr_t build,uintptr_t world,uintptr_t parent,uintptr_t delta,const float *raw) {
    unsigned p=mx_state.program;
    const MxUniforms *a=&mx_state.values;
    if(!p||mx_state.seen!=1||a->value[4][2]>0){MCNT(18);return 0;}
    int verb=0,vao=0,buf=0,active=0,tex=0;
    mg.GetIntegerv(0x8b8d,&verb);
    mg.GetIntegerv(0x8894,&buf);
    mg.GetIntegerv(0x85b5,&vao);
    mg.GetIntegerv(0x84e0,&active);
    mg.GetIntegerv(0x8069,&tex);
    if((unsigned)verb!=p||!buf||!tex||active!=0x84c0){MCNT(19);return 0;}
    if(!mx_shader.program){
        if(!mx_make_shader(p)){MCNT(20);mx_status(-5);mx_fullstop=1;return 0;}
        __atomic_store_n(&mx_active_program,p,__ATOMIC_RELEASE);
    }
    if(mx_shader.original!=p){MCNT(21);return 0;}
    float m[MX_MAX][16];
    memcpy(m[0],raw,64);
    mx_trans(m[0]);
    if(memcmp(m[0],a->value[2],64)){MCNT(28);return 0;}
    MxGeometry *g=mx_mesh(b,build,(unsigned)buf,(unsigned)vao,0);
    if(!g)return 0;
    for(unsigned j=1;j<b->m;j++)mx_make_matrix(m[j],b->v[j].el,world,parent,delta);
    mg.UseProgram(mx_shader.program);
    mg.BindVertexArray(g->vao);
    mx_shader_values(&mx_shader,a);
    mg.UniformMatrix4fv(mx_shader.loc[2],(int)g->m,0,m[0]);
    if(mg.GetError()){
        mg.BindVertexArray((unsigned)vao);mg.UseProgram(p);
        MCNT(30);mx_status(-6);mx_fullstop=1;return 0;
    }
    mg.DrawArrays(4,0,(int)g->vert);
    unsigned err=mg.GetError();
    mg.BindVertexArray((unsigned)vao);
    mg.UseProgram(p);
    if(err){MCNT(31);mx_status(-7);mx_fullstop=1;return 0;}
    MCNT(16);MADD(17,g->m);
    return 1;
}