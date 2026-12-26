#include "r3_hooks.inc"
/* This table is part of the same, selected Win64 profile as
 * the existing client. Resolve the current LuaJIT2 ANGLE pair, including
 * its optional context wrapper. An unfamiliar owner always keeps its slot.
 */
static int mx_watching;
/* A guard for both names used by WildRender. Do not load any module in
   order to identify it. A resident DLL owns its hooks until process exit. */
static int fl_wild_resident(void) {
    return GetModuleHandleW(L"plugin_dst_batch.dll")!=NULL ||
           GetModuleHandleW(L"dst_batch.dll")!=NULL;
}
static int r3_load_api(HMODULE gl){
#define R3_LOAD(t,n,sig) r3g.n=(__typeof__(r3g.n))(void*)GetProcAddress(gl,"gl"#n); if(!r3g.n && \
    strcmp(#n,"CopyBufferSubData") && strcmp(#n,"GenVertexArrays") && strcmp(#n,"BindVertexArray") && \
    strcmp(#n,"DeleteVertexArrays") && strcmp(#n,"MapBufferRange") && strcmp(#n,"UnmapBuffer"))return 0;
    MX_FN(R3_LOAD)
    R3_LOAD(0,GetShaderSource,0) R3_LOAD(0,GetShaderInfoLog,0) R3_LOAD(0,GetProgramInfoLog,0)
    R3_LOAD(0,GetAttribLocation,0) R3_LOAD(0,DisableVertexAttribArray,0)
    R3_LOAD(0,ActiveTexture,0) R3_LOAD(0,BindTexture,0) R3_LOAD(0,DrawElements,0)
    R3_LOAD(0,Uniform1i,0) R3_LOAD(0,IsEnabled,0)
    R3_LOAD(0,MapBufferRange,0) R3_LOAD(0,UnmapBuffer,0)
#undef R3_LOAD
    return 1;
}
static int r3_verify_entry(unsigned offset,const char *name,const void *driver,void *event){
    void **slot=(void**)(g_srv_base+offset);
    if(!driver||*slot!=driver||!fl_stage(slot,&event,sizeof(event))){
        fl_log("FrameLab render path left unchanged: %s",name);return 0;
    }
    return 1;
}
static int r3_stage(int full){
    HMODULE gl=GetModuleHandleW(L"ds_GLESv2.dll"),egl=GetModuleHandleW(L"ds_libEGL.dll");
    if(!gl||!egl){
        gl=GetModuleHandleW(L"libGLESv2.dll");egl=GetModuleHandleW(L"libEGL.dll");
    }
    if(!gl||!egl||!r3_load_api(gl)){
        if(full)r3_status(-9);
        return 0;
    }
    r3_swap=(__typeof__(r3_swap))(void*)GetProcAddress(egl,"eglSwapBuffers");
    r3_current=(__typeof__(r3_current))(void*)GetProcAddress(egl,"eglGetCurrentContext");
    if(!r3_current||!r3_verify_entry(FL_RVA_EGL_SWAP,"eglSwapBuffers",(const void*)r3_swap,(void*)r3_swap_event))return 0;
#define R3_APPLY(offset,name,driver) \
    if(!r3_verify_entry(offset,"gl"#name,(const void*)(driver),(void*)r3_on_##name))return 0;
#define R3_ENTRY(offset,name) R3_APPLY(offset,name,r3g.name)
    R3_ENTRY(FL_RVA_R3_LINKPROGRAM,LinkProgram)
    R3_ENTRY(FL_RVA_R3_DELETEPROGRAM,DeleteProgram)
    R3_ENTRY(FL_RVA_R3_BUFFERDATA,BufferData)
    R3_ENTRY(FL_RVA_R3_DELETEBUFFERS,DeleteBuffers)
    if(!full)return 1;
    r3_current_call=*(__typeof__(r3_current_call)*)(g_srv_base+FL_RVA_R3_MAKECURRENT);
    if((void*)r3_current_call!=(void*)GetProcAddress(egl,"eglMakeCurrent")){
        HMODULE m=NULL;
        if(!r3_current_call||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)(void*)r3_current_call,&m)||
          !m||m!=GetModuleHandleW(L"plugin_render_angle.dll"))return 0;
    }
    if(!r3_verify_entry(FL_RVA_R3_MAKECURRENT,"eglMakeCurrent",(const void*)r3_current_call,(void*)r3_context_event))return 0;
    R3_ENTRY(FL_RVA_R3_UNIFORM1I,Uniform1i)
    R3_ENTRY(FL_RVA_R3_UNIFORM3FV,Uniform3fv)
    R3_ENTRY(FL_RVA_R3_UNIFORM4FV,Uniform4fv)
    R3_ENTRY(FL_RVA_R3_UNIFORMMATRIX4FV,UniformMatrix4fv)
    R3_ENTRY(FL_RVA_R3_ENABLEVERTEXATTRIBARRAY,EnableVertexAttribArray)
    R3_ENTRY(FL_RVA_R3_VERTEXATTRIBPOINTER,VertexAttribPointer)
    R3_ENTRY(FL_RVA_R3_USEPROGRAM,UseProgram)
    R3_ENTRY(FL_RVA_R3_DISABLEVERTEXATTRIBARRAY,DisableVertexAttribArray)
    R3_ENTRY(FL_RVA_R3_ACTIVETEXTURE,ActiveTexture)
    R3_ENTRY(FL_RVA_R3_DRAWELEMENTS,DrawElements)
    R3_ENTRY(FL_RVA_R3_DRAWARRAYS,DrawArrays)
    R3_ENTRY(FL_RVA_R3_BINDBUFFER,BindBuffer)
    R3_ENTRY(FL_RVA_R3_GETERROR,GetError)
    R3_ENTRY(FL_RVA_R3_BINDTEXTURE,BindTexture)
#define R3_ENDPOINT(offset,name,proto,args) \
    r3_##name=(__typeof__(r3_##name))(void*)GetProcAddress(gl,"gl"#name); \
    R3_APPLY(offset,name,r3_##name)
    R3_ENDPOINT(FL_RVA_R3_DELETETEXTURES,DeleteTextures,0,0)
    R3_ENDPOINT(FL_RVA_R3_TEXPARAMETERI,TexParameteri,0,0)
    R3_BOUNDARIES(R3_ENDPOINT)
#undef R3_ENDPOINT
#undef R3_ENTRY
#undef R3_APPLY
    return 1;
}
static void r3_install_graphics(void){
    int mark=fl_count;
    if((fl_context.process.compat&FL_COMPAT_WILD)||fl_wild_resident()){
        if(r3_selected)r3_status(-2);
        return;
    }
    if(!r3_stage(r3_selected)){
        fl_count=mark;
        if(r3_selected&&r3_read_status()>=0)r3_status(-3);
        return;
    }
    if(r3_selected){r3_installed=1;r3_status(1);}
    else mx_watching=1;
}
