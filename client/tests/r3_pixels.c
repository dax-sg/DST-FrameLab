/* Win64 offscreen regression. No game process, window, network or game writes.
 * r3_verify.py supplies the user's two local ANGLE libraries and shaders.
 */
#define FL_UNIT 1
#include "../src/framelab.c"
#define OK(e) do { if(!(e)){fprintf(stderr,"R3 test failure at %d: %s\n",__LINE__,#e);exit(1);} } while(0)
#define W 96
#define H 72
static HMODULE gl,egl;
static void *display,*surface,*context,*additional;
static void (*colour)(float,float,float,float);
static void (*gen_tex)(int,unsigned*);
static unsigned (*terminate)(void*);
static unsigned (*free_ctx)(void*,void*);
static unsigned (*free_surface)(void*,void*);
static unsigned (*egl_error)(void);
static int es2,legacy;
static void setup(int vulkan){
    gl=LoadLibraryW(es2?L"libGLESv2.dll":L"ds_GLESv2.dll");egl=LoadLibraryW(es2?L"libEGL.dll":L"ds_libEGL.dll");
    OK(gl&&egl&&r3_load_api(gl));
#define LOAD(h,t,n) do{ t=(__typeof__(t))(void*)GetProcAddress(h,n); OK(t); }while(0)
    void *(*lookup)(const char*);
    unsigned (*init)(void*,int*,int*);
    unsigned (*choose)(void*,const int*,void**,int,int*);
    void *(*ctx)(void*,void*,void*,const int*);
    void *(*surf)(void*,void*,const int*);
    void *(*platform)(unsigned,void*,const int*);
    LOAD(egl,lookup,"eglGetProcAddress");LOAD(egl,init,"eglInitialize");
    LOAD(egl,egl_error,"eglGetError");LOAD(egl,choose,"eglChooseConfig");
    LOAD(egl,ctx,"eglCreateContext");LOAD(egl,surf,"eglCreatePbufferSurface");
    LOAD(egl,r3_current,"eglGetCurrentContext");LOAD(egl,r3_current_call,"eglMakeCurrent");
    LOAD(egl,free_surface,"eglDestroySurface");LOAD(egl,free_ctx,"eglDestroyContext");
    LOAD(egl,terminate,"eglTerminate");
    platform=(__typeof__(platform))lookup("eglGetPlatformDisplayEXT");
    OK(platform||legacy);
    int attr[]={0x3203,vulkan?0x3450:0x3208,0x3038};
    if(legacy){
        void *(*get_display)(void*);
        LOAD(egl,get_display,"eglGetDisplay");display=get_display(NULL);
    }else display=platform(0x3202,NULL,attr);
    if(!display||!init(display,NULL,NULL)){fprintf(stderr,"EGL init error %x\n",egl_error());exit(2);}
    int opts[]={0x3033,1,0x3040,es2?4:64,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3025,24,0x3026,8,0x3038};
    int pb[]={0x3057,W,0x3056,H,0x3038},api[]={0x3098,es2?2:3,(es2&&!legacy)?0x3483:0x3038,0,0x3038};
    int n=0;void *config=NULL;
    OK(choose(display,opts,&config,1,&n)&&n==1);
    surface=surf(display,config,pb);context=ctx(display,config,NULL,api);
    OK(surface&&context&&r3_current_call(display,surface,surface,context));
    additional=ctx(display,config,NULL,api);OK(additional);
    printf("API %s / %s\n",r3g.GetString(0x1f02),r3g.GetString(0x1f01));fflush(stdout);
    LOAD(gl,colour,"glClearColor");LOAD(gl,gen_tex,"glGenTextures");
    LOAD(gl,r3_DeleteTextures,"glDeleteTextures");LOAD(gl,r3_TexParameteri,"glTexParameteri");
#define BIND(off,name,proto,args) LOAD(gl,r3_##name,"gl"#name);
    R3_BOUNDARIES(BIND)
#undef BIND
#undef LOAD
    r3_Viewport(0,0,W,H);r3_Enable(0x0be2);r3_BlendFunc(1,0x0303);
    r3_Disable(0x0bd0);
    OK(!r3g.GetError());
}
static unsigned scene_program(int variant){
    unsigned p=r3g.CreateProgram();
    for(int i=0;i<2;i++){
        char f[32];snprintf(f,sizeof(f),"input%d%d.txt",variant,i);
        FILE *fp=fopen(f,"rb");OK(fp);
        char src[R3_TEXT_MAX]={0};size_t n=fread(src,1,sizeof(src)-1,fp);fclose(fp);
        OK(n>200);
        unsigned part=r3_compile(i?R3_PIXEL:R3_VERTEX,src);OK(part);
        r3g.AttachShader(p,part);r3g.DeleteShader(part);
    }
    r3g.BindAttribLocation(p,0,"POS2D_UV");r3g.LinkProgram(p);
    int ok=0;r3g.GetProgramiv(p,0x8b82,&ok);OK(ok);
    return p;
}
static unsigned tex[18],buffers[3],programs[4];
static const float row[][4]={
    {-.33f,-.27f,.2f,.2f},{.33f,-.27f,.8f,.2f},{-.33f,.27f,.2f,.8f},
    {-.33f,.27f,.2f,.8f},{.33f,-.27f,.8f,.2f},{.33f,.27f,.8f,.8f}
};
static void upload_geometry(void);
static void assets(void){
    gen_tex(18,tex);r3g.GenBuffers(3,buffers);
    for(int i=0;i<18;i++){
        const unsigned char pixel[]={(unsigned char)(20+7*i),(unsigned char)(135-5*i),(unsigned char)(60+i),175};
        r3g.BindTexture(R3_TEX,tex[i]);
        r3_TexParameteri(R3_TEX,0x2801,0x2600);r3_TexParameteri(R3_TEX,0x2800,0x2600);
        r3_TexImage2D(R3_TEX,0,0x1908,1,1,0,0x1908,0x1401,pixel);
    }
    upload_geometry();
    for(int i=0;i<4;i++)programs[i]=scene_program(i);
    OK(!r3g.GetError());
}
static void upload_geometry(void){
    r3_on_BindBuffer(R3_ARRAY,buffers[0]);
    r3_on_BufferData(R3_ARRAY,sizeof(row),row,0x88e4);
    float more[6][4];memcpy(more,row,sizeof(more));
    for(int i=0;i<6;i++)more[i][2]+=2;
    r3_on_BindBuffer(R3_ARRAY,buffers[1]);r3_on_BufferData(R3_ARRAY,sizeof(more),more,0x88e4);
    const unsigned short order[]={0,1,2,3,4,5};
    r3_on_BindBuffer(R3_INDEX,buffers[2]);r3_on_BufferData(R3_INDEX,sizeof(order),order,0x88e4);
}
static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
static void paint(int v,unsigned char *dst){
    unsigned p=programs[v];
    colour(.03f,.09f,.12f,1);r3_on_Clear(0x4000|0x0400|0x0100);
    r3_on_UseProgram(p);
    int skin=v&1,bloom=v>=2;
    for(int i=0;i<(bloom?2:5);i++){
        char key[32];snprintf(key,sizeof(key),"SAMPLER[%d]",i);
        r3_on_ActiveTexture(R3_UNIT+i);r3_on_BindTexture(R3_TEX,tex[i]);
        r3_on_Uniform1i(r3g.GetUniformLocation(p,key),i);
    }
    r3_on_EnableVertexAttribArray(0);
    for(int i=0;i<R3_WORLD;i++){
        int loc=r3g.GetUniformLocation(p,r3_fields[i]);
        if(loc<0)continue;
        float v4[]={0,0,1,1};if(i==R3_BLEND)v4[0]=.2f;
        if(r3_width[i]==16)r3_on_UniformMatrix4fv(loc,1,0,identity);
        else if(r3_width[i]==3){v4[2]=0;r3_on_Uniform3fv(loc,1,v4);}
        else r3_on_Uniform4fv(loc,1,v4);
    }
    int world=r3g.GetUniformLocation(p,skin?"fastanim_xform":"MatrixW");
    int bone=r3g.GetUniformLocation(p,"fastanim_bones[0]");
    int tint=r3g.GetUniformLocation(p,"COLOUR_XFORM"),params=r3g.GetUniformLocation(p,"PARAMS");
    for(int j=0;j<44;j++){
        for(int k=0;k<2;k++){
            r3_on_ActiveTexture(R3_UNIT+k);r3_on_BindTexture(R3_TEX,tex[(j+3*k)%18]);
            r3_on_TexParameteri(R3_TEX,0x2800,0x2600);
        }
        float transform[16],mult[16],par[]={0,.2f+.2f*(j%3),0};
        memcpy(transform,identity,64);memcpy(mult,identity,64);
        transform[12]=((j%7)-3)*.22f;transform[13]=((j/7)-3)*.20f;
        mult[5]=.45f+.11f*(j%3);
        if(j==4)memset(mult,0,64);
        r3_on_UniformMatrix4fv(world,1,0,transform);
        if(!bloom){r3_on_Uniform3fv(params,1,par);r3_on_UniformMatrix4fv(tint,1,0,mult);}
        if(skin){
            float b[8]={1,.05f,-.05f,.87f,0,.01f*(j%3),0,0};
            r3_on_Uniform4fv(bone,2,b);
        }
        r3_on_BindBuffer(R3_ARRAY,buffers[(j/3)%2]);
        r3_on_VertexAttribPointer(0,4,0x1406,0,16,NULL);
        if(j==12){r3_on_Enable(0x0c11);r3_on_Scissor(4,2,62,45);}
        if(j==16)r3_on_Disable(0x0c11);
        if(j==1||j==29)r3_on_BlendFunc(1,0x0303);
        if(j==8)r3_on_ColorMask(0,0,0,0);
        if(j==9)r3_on_ColorMask(1,1,1,1);
        if(j==17){r3_on_Enable(0x0b90);r3_on_StencilFunc(0x0200,0,255);}
        if(j==18){r3_on_StencilFunc(0x0207,0,255);r3_on_Disable(0x0b90);}
        if(j%4==3)r3_on_DrawElements(4,6,0x1403,NULL);
        else r3_on_DrawArrays(4,0,6);
    }
    r3_on_ReadPixels(0,0,W,H,0x1908,0x1401,dst);
    OK(!r3_on_GetError());
}
static unsigned char ref[4][W*H*4],actual[W*H*4];
static void masks(void){
    /* Transparent colour can still alter depth or a stencil replacement. */
    OK(r3_no_writes());
    r3_on_Enable(0x0b71);r3_on_DepthMask(1);OK(!r3_no_writes());
    r3_on_DepthMask(0);OK(r3_no_writes());r3_on_DepthMask(1);r3_on_Disable(0x0b71);
    r3_on_Enable(0x0b90);r3_on_StencilMask(0xff);
    r3_on_StencilOp(0x1e00,0x1e00,0x1e01);OK(!r3_no_writes());
    r3_on_StencilMask(0);OK(r3_no_writes());r3_on_StencilMask(0xff);
    r3_on_StencilOp(0x1e00,0x1e00,0x1e00);r3_on_Disable(0x0b90);
    r3_on_BlendFunc(1,0);OK(!r3_no_writes());r3_on_BlendFunc(1,0x0303);OK(r3_no_writes());
    OK(!r3g.GetError());
}
static unsigned calls_to_error;
static unsigned (*real_error)(void);
static unsigned fault(void){
    unsigned err=real_error();
    if(++calls_to_error==2)return 0x0502;
    return err;
}
static void verify(int v){
    unsigned diff=0,peak=0,visible=0;
    for(unsigned i=0;i<sizeof(actual);i++){
        unsigned d=(unsigned)abs((int)actual[i]-ref[v][i]);
        if(d>peak)peak=d;
        if(d)diff++;
        if(ref[v][i]!=ref[v][i%4])visible++;
    }
    printf("pass=%d diffBytes=%u peak=%u visible=%u\n",v,diff,peak,visible);
    OK(visible>100&&peak==0);
}
int main(int argc,char **argv){
    OK(argc==3);
    legacy=!strcmp(argv[2],"stock");
    es2=legacy||!strcmp(argv[2],"es2");
    setup(!strcmp(argv[1],"vulkan"));assets();
    for(int i=0;i<4;i++)paint(i,ref[i]);
    r3_installed=1;r3_wanted=1;r3_present();
    OK(r3_render&&r3_render->enabled&&r3_render->es2==es2);masks();
    if(es2){
        /* Previously uploaded buffers must fall back until observed. */
        paint(0,actual);verify(0);OK(!r3_counters[R3_SAVED]);
        r3_wanted=0;r3_present();
        OK(!r3_render->vao&&!r3_render->enabled);
        upload_geometry();
        OK(r3_render->used>0);
        r3_wanted=1;r3_present();
        OK(!r3_render->vao);
    }
    OK(!r3_mask_opt);
    paint(0,actual);verify(0);
    OK(!r3_counters[R3_MASKED]&&!r3_counters[R3_STABLE_STATE]);
    if(es2){
        uint64_t before=r3_counters[R3_SAVED];
        r3_wanted=0;r3_present();OK(!r3_render->enabled&&r3_render->used);
        r3_wanted=1;r3_present();paint(0,actual);verify(0);
        OK(r3_counters[R3_SAVED]>before);
    }
    r3_mask_opt=1;r3_barrier();
    for(int i=0;i<4;i++){
        uint64_t before=r3_counters[R3_SAVED];paint(i,actual);
        printf("variant %d in=%llu saved=%llu shader_fail=%llu buffer=%llu status=%d\n",i,
            (unsigned long long)r3_counters[R3_IN],(unsigned long long)r3_counters[R3_SAVED],
            (unsigned long long)r3_counters[R3_SHADERFAIL],(unsigned long long)r3_counters[R3_BADBUFFER],r3_read_status());
        verify(i);OK(r3_counters[R3_SAVED]>before);
    }
    OK(r3_counters[R3_SKIN]&&r3_counters[R3_BLOOM]&&r3_counters[R3_MULTITEX]&&
       r3_counters[R3_MULTIMAT]&&r3_counters[R3_TRANSPARENT]>=2&&(es2||r3_counters[R3_SAMPLER]));
    r3_on_BindBuffer(R3_ARRAY,buffers[0]);r3_on_BufferData(R3_ARRAY,sizeof(row),row,0x88e4);
    OK(r3_counters[R3_GEO_HIT]&&r3_counters[R3_GEO_MISS]&&
       r3_counters[R3_MASKED]>=8&&r3_counters[R3_STABLE_STATE]>0);
    printf("geometry=%llu misses=%llu masked=%llu stable=%llu\n",
        (unsigned long long)r3_counters[R3_GEO_HIT],(unsigned long long)r3_counters[R3_GEO_MISS],
        (unsigned long long)r3_counters[R3_MASKED],(unsigned long long)r3_counters[R3_STABLE_STATE]);
    OK(r3_counters[R3_DIRTY]);paint(0,actual);verify(0);
    OK(r3_counters[R3_REPEATED]>0&&r3_counters[R3_SOURCES]>0);
    /* Reuse a GL name with new geometry, then restore the original data. */
    float changed[6][4];memcpy(changed,row,sizeof(row));
    for(int k=0;k<6;k++)changed[k][0]+=.15f;
    r3_on_BindBuffer(R3_ARRAY,buffers[0]);r3_on_BufferData(R3_ARRAY,sizeof(changed),changed,0x88e4);
    paint(0,actual);OK(memcmp(actual,ref[0],sizeof(actual)));
    r3_on_BindBuffer(R3_ARRAY,buffers[0]);r3_on_BufferData(R3_ARRAY,sizeof(row),row,0x88e4);
    paint(0,actual);verify(0);
    r3_leave_world();r3_present();
    OK(!r3_render->enabled&&!r3_render->used&&!r3_render->vao&&!r3_render->vbo&&r3_read_status()==1);
    r3_wanted=1;r3_present();if(es2)upload_geometry();paint(0,actual);verify(0);OK(r3_read_status()==3);
    puts("R3 stencil/depth/blend guards, buffer replacement and world reset OK");
    /* Real EGL detach and real alternate context. Exercise the normal hook,
       a missed MakeCurrent, the disabled state, and fail-closed recovery. */
    OK(r3_context_event(display,NULL,NULL,NULL));
    r3_present();OK(!r3_active()&&!r3_render->used);
    OK(r3_current_call(display,surface,surface,additional));
    r3_present();r3_present();OK(!r3_active()&&r3_query(916)==1);
    r3_present();OK(r3_active()&&r3_query(915)==1);
    OK(r3_current_call(display,surface,surface,context));
    OK(!r3_active()&&!r3_buffer_owner());
    r3_present();OK(!r3_active()&&!r3_render->used);
    r3_wanted=0;r3_present();r3_present();OK(!r3_active());
    r3_wanted=1;r3_present();r3_present();
    OK(r3_active()&&r3_query(915)==2&&r3_query(916)==0);
    OK(free_ctx(display,additional));
    if(es2)upload_geometry();
    paint(0,actual);verify(0);
    r3_life.poll=0;
    r3_visibility(&r3_life,r3_render,1);OK(!r3_active()&&r3_query(917)==1);
    r3_present();r3_present();OK(!r3_active());
    r3_present();OK(r3_active()&&r3_query(918)==1&&r3_query(915)==2);
    paint(0,actual);verify(0);
    puts("P16 EGL two recoveries, manual pause, visibility state and pixels OK");
    /* Before-submit failure must leave precisely the reference image. */
    real_error=r3g.GetError;r3g.GetError=fault;paint(1,actual);r3g.GetError=real_error;
    verify(1);OK(r3_read_status()==-7&&r3_counters[R3_FAILED]==1&&r3_counters[R3_REPLAYS]);
    r3_present();r3_present();r3_present();
    OK(r3_read_status()==-7&&!r3_active()&&r3_query(915)==2);
    r3_cleanup(r3_render,1);free(r3_render);r3_render=NULL;r3_thread=0;
    r3g.UseProgram(0);
    for(int i=0;i<4;i++)r3g.DeleteProgram(programs[i]);
    r3g.DeleteBuffers(3,buffers);r3_DeleteTextures(18,tex);
    OK(!r3g.GetError());r3_current_call(display,NULL,NULL,NULL);
    free_surface(display,surface);free_ctx(display,context);terminate(display);
    puts("R3 offscreen comparison OK");return 0;
}
