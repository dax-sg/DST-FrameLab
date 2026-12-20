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
#if FL_GAME_BUILD == 765779
    if(!r3_current||!r3_verify_entry(0x4bb4d8,"eglSwapBuffers",(const void*)r3_swap,(void*)r3_swap_event))return 0;
#else
    if(!r3_current||!r3_verify_entry(0x4c04d0,"eglSwapBuffers",(const void*)r3_swap,(void*)r3_swap_event))return 0;
#endif
#define R3_APPLY(offset,name,driver) \
    if(!r3_verify_entry(offset,"gl"#name,(const void*)(driver),(void*)r3_on_##name))return 0;
#define R3_ENTRY(offset,name) R3_APPLY(offset,name,r3g.name)
#if FL_GAME_BUILD == 765779
    R3_ENTRY(0x4bb550,LinkProgram)
    R3_ENTRY(0x4bb600,DeleteProgram)
    R3_ENTRY(0x4bb638,BufferData)
    R3_ENTRY(0x4bb640,DeleteBuffers)
#else
    R3_ENTRY(0x4c0548,LinkProgram)
    R3_ENTRY(0x4c05f8,DeleteProgram)
    R3_ENTRY(0x4c0630,BufferData)
    R3_ENTRY(0x4c0638,DeleteBuffers)
#endif
    if(!full)return 1;
#if FL_GAME_BUILD == 765779
    r3_current_call=*(__typeof__(r3_current_call)*)(g_srv_base+0x4bb4f0);
#else
    r3_current_call=*(__typeof__(r3_current_call)*)(g_srv_base+0x4c04e8);
#endif
    if((void*)r3_current_call!=(void*)GetProcAddress(egl,"eglMakeCurrent")){
        HMODULE m=NULL;
        if(!r3_current_call||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)(void*)r3_current_call,&m)||
          !m||m!=GetModuleHandleW(L"plugin_render_angle.dll"))return 0;
    }
#if FL_GAME_BUILD == 765779
    if(!r3_verify_entry(0x4bb4f0,"eglMakeCurrent",(const void*)r3_current_call,(void*)r3_context_event))return 0;
    R3_ENTRY(0x4bb580,Uniform1i)
    R3_ENTRY(0x4bb5a0,Uniform3fv)
    R3_ENTRY(0x4bb5a8,Uniform4fv)
    R3_ENTRY(0x4bb5c0,UniformMatrix4fv)
    R3_ENTRY(0x4bb618,EnableVertexAttribArray)
    R3_ENTRY(0x4bb620,VertexAttribPointer)
    R3_ENTRY(0x4bb628,UseProgram)
    R3_ENTRY(0x4bb648,DisableVertexAttribArray)
    R3_ENTRY(0x4bb658,ActiveTexture)
    R3_ENTRY(0x4bb700,DrawElements)
    R3_ENTRY(0x4bb708,DrawArrays)
    R3_ENTRY(0x4bb710,BindBuffer)
    R3_ENTRY(0x4bb718,GetError)
    R3_ENTRY(0x4bb728,BindTexture)
#else
    if(!r3_verify_entry(0x4c04e8,"eglMakeCurrent",(const void*)r3_current_call,(void*)r3_context_event))return 0;
    R3_ENTRY(0x4c0578,Uniform1i)
    R3_ENTRY(0x4c0598,Uniform3fv)
    R3_ENTRY(0x4c05a0,Uniform4fv)
    R3_ENTRY(0x4c05b8,UniformMatrix4fv)
    R3_ENTRY(0x4c0610,EnableVertexAttribArray)
    R3_ENTRY(0x4c0618,VertexAttribPointer)
    R3_ENTRY(0x4c0620,UseProgram)
    R3_ENTRY(0x4c0640,DisableVertexAttribArray)
    R3_ENTRY(0x4c0650,ActiveTexture)
    R3_ENTRY(0x4c06e0,DrawElements)
    R3_ENTRY(0x4c06e8,DrawArrays)
    R3_ENTRY(0x4c06f0,BindBuffer)
    R3_ENTRY(0x4c0700,GetError)
    R3_ENTRY(0x4c06f8,BindTexture)
#endif
#define R3_ENDPOINT(offset,name,proto,args) \
    r3_##name=(__typeof__(r3_##name))(void*)GetProcAddress(gl,"gl"#name); \
    R3_APPLY(offset,name,r3_##name)
#if FL_GAME_BUILD == 765779
    R3_ENDPOINT(0x4bb6b0,DeleteTextures,0,0)
    R3_ENDPOINT(0x4bb770,TexParameteri,0,0)
#else
    R3_ENDPOINT(0x4c06a8,DeleteTextures,0,0)
    R3_ENDPOINT(0x4c0768,TexParameteri,0,0)
#endif
    R3_BOUNDARIES(R3_ENDPOINT)
#undef R3_ENDPOINT
#undef R3_ENTRY
#undef R3_APPLY
    return 1;
}
static void r3_install_graphics(void){
    int mark=fl_count;
    if((fl_compat&FL_COMPAT_WILD)||fl_wild_resident()){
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
