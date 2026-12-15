/* Private GLES bindings for the Win64 Vulkan path. No exported resources. */
#define MX_FN(F) \
 F(unsigned char,IsProgram,(unsigned)) F(unsigned,GetError,(void)) F(void,GetIntegerv,(unsigned,int*)) \
 F(const char*,GetString,(unsigned)) F(void,GetProgramiv,(unsigned,unsigned,int*)) \
 F(void,GetAttachedShaders,(unsigned,int,int*,unsigned*)) \
 F(void,GetShaderiv,(unsigned,unsigned,int*)) \
 F(void,GetActiveUniform,(unsigned,unsigned,int,int*,int*,unsigned*,char*)) \
 F(void,GetUniformiv,(unsigned,int,int*)) F(void,GetUniformfv,(unsigned,int,float*)) \
 F(void,GetVertexAttribiv,(unsigned,unsigned,int*)) F(void,GetVertexAttribPointerv,(unsigned,unsigned,void**)) \
 F(void,GetBufferParameteriv,(unsigned,unsigned,int*)) F(int,GetUniformLocation,(unsigned,const char*)) \
 F(unsigned,CreateProgram,(void)) F(unsigned,CreateShader,(unsigned)) \
 F(void,ShaderSource,(unsigned,int,const char*const*,const int*)) \
 F(void,CompileShader,(unsigned)) F(void,AttachShader,(unsigned,unsigned)) \
 F(void,BindAttribLocation,(unsigned,unsigned,const char*)) \
 F(void,LinkProgram,(unsigned)) F(void,UseProgram,(unsigned)) \
 F(void,DeleteShader,(unsigned)) F(void,DeleteProgram,(unsigned)) \
 F(void,Uniform1iv,(int,int,const int*)) F(void,Uniform3fv,(int,int,const float*)) \
 F(void,Uniform4fv,(int,int,const float*)) F(void,UniformMatrix4fv,(int,int,unsigned char,const float*)) \
 F(void,GenBuffers,(int,unsigned*)) F(void,BindBuffer,(unsigned,unsigned)) \
 F(void,DeleteBuffers,(int,const unsigned*)) F(void,BufferData,(unsigned,intptr_t,const void*,unsigned)) \
 F(void,BufferSubData,(unsigned,intptr_t,intptr_t,const void*)) \
 F(void,CopyBufferSubData,(unsigned,unsigned,intptr_t,intptr_t,intptr_t)) \
 F(void,GenVertexArrays,(int,unsigned*)) F(void,BindVertexArray,(unsigned)) \
 F(void,DeleteVertexArrays,(int,const unsigned*)) F(void,EnableVertexAttribArray,(unsigned)) \
 F(void,VertexAttribPointer,(unsigned,int,unsigned,unsigned char,int,const void*)) \
 F(void,DrawArrays,(unsigned,int,int))
#define MX_DECL(ret,name,args) ret (*name)args;
typedef struct MxApi {MX_FN(MX_DECL)} MxApi;
static MxApi mg;
static int mx_import(void){
    HMODULE dll;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                (LPCWSTR)(void*)*g_iat_glUniformMatrix4fv,&dll))return 0;
#define MX_GL(ret,name,args) mg.name=(ret(*)args)(void*)GetProcAddress(dll,"gl"#name); if(!mg.name)return 0;
    MX_FN(MX_GL)
#undef MX_GL
    const char *ver=mg.GetString(0x1f02), *renderer=mg.GetString(0x1f01);
    return ver&&renderer&&strstr(ver,"OpenGL ES 3.")&&strstr(renderer,"Vulkan");
}