/* One triangle list, no degenerate vertices or instance padding. */
typedef struct MxShader {
    unsigned program,original;
    int loc[11],samplers[5];
    MxUniforms last;
    unsigned valid;
} MxShader;
static MxShader mx_shader;
static int mx_make_shader(unsigned p) {
    MxShader *q=&mx_shader;
    int attrs=0,unif=0,limit=0;
    mg.GetProgramiv(p,0x8b89,&attrs);
    mg.GetProgramiv(p,0x8b86,&unif);
    mg.GetIntegerv(0x8dfb,&limit);
    if(attrs!=1||unif!=11||mg.GetUniformLocation(p,"MatrixW")!=2||
       mg.GetUniformLocation(p,"MatrixP")!=0||mg.GetUniformLocation(p,"MatrixV")!=1||limit<MX_MAX*4+16)return 0;
    static const unsigned expect[]={35676,35676,35676,35666,35665,35665,35666,35666,35666,35676,35678};
    char names[11][64];
    for(int k=0;k<11;k++) {
        int sz=0;unsigned ty=0;
        mg.GetActiveUniform(p,k,64,NULL,&sz,&ty,names[k]);
        if(ty!=expect[k]||sz!=(k==10?5:1) || mg.GetUniformLocation(p,names[k])!=k)return 0;
    }
    if(strcmp(names[4],"FLOAT_PARAMS"))return 0;
    for(int j=0;j<5;j++)mg.GetUniformiv(p,10+j,q->samplers+j);
    unsigned attached[8],fragment=0;
    int n=0;
    mg.GetAttachedShaders(p,8,&n,attached);
    for(int j=0;j<n;j++){
        int ty=0;mg.GetShaderiv(attached[j],0x8b4f,&ty);
        if(ty==0x8b30)fragment=attached[j];
    }
    if(!fragment)return 0;
    const char *vert=
        "attribute vec4 poseXYUV;\n"
        "attribute float part;\n"
        "uniform mat4 MatrixP,MatrixV;\n"
        "uniform mat4 objectToWorld[96];\n"
        "varying MESH_PRECISION vec3 PS_POS, PS_TEXCOORD;\n"
        "void main(){\n"
        "  vec4 position=objectToWorld[int(part)]*vec4(poseXYUV.xy,0.,1.);\n"
        "  vec2 encoded=poseXYUV.zw;\n"
        "  float slice=floor(encoded.x*.5);\n"
        "  PS_TEXCOORD=vec3(encoded-vec2(2.*slice,0.),slice);\n"
        "  PS_POS=position.xyz;\n"
        "  gl_Position=(MatrixP*MatrixV)*position;\n"
        "}\n";
    const char *precision[]={"#define MESH_PRECISION highp\n","#define MESH_PRECISION mediump\n","#define MESH_PRECISION lowp\n"};
    for(int j=0;j<3;j++){
        const char *src[]={"#version 100\nprecision highp float;\n",precision[j],vert};
        unsigned v=mg.CreateShader(0x8b31);
        if(!v)return 0;
        mg.ShaderSource(v,3,src,NULL);mg.CompileShader(v);
        int ok=0;mg.GetShaderiv(v,0x8b81,&ok);
        if(!ok){mg.DeleteShader(v);return 0;}
        unsigned next=mg.CreateProgram();
        if(!next){mg.DeleteShader(v);return 0;}
        mg.AttachShader(next,v);mg.AttachShader(next,fragment);
        mg.BindAttribLocation(next,0,"poseXYUV");
        mg.BindAttribLocation(next,1,"part");
        mg.LinkProgram(next);mg.GetProgramiv(next,0x8b82,&ok);
        mg.DeleteShader(v);
        if(!ok){mg.DeleteProgram(next);continue;}
        for(int k=0;k<11;k++)q->loc[k]=mg.GetUniformLocation(next,k==2?"objectToWorld[0]":names[k]);
        if(q->loc[2]<0||q->loc[0]<0||q->loc[1]<0||q->loc[10]<0||mg.GetError()){
            mg.DeleteProgram(next);return 0;
        }
        q->program=next;q->original=p;
        return 1;
    }
    return 0;
}
static void mx_shader_values(MxShader *q,const MxUniforms *a){
    if(!q->valid)mg.Uniform1iv(q->loc[10],5,q->samplers);
    for(unsigned k=0;k<10;k++)if(k!=2 && q->loc[k]>=0){
        size_t bytes=widths10[k];
        if(q->valid&&!memcmp(q->last.value[k],a->value[k],bytes))continue;
        memcpy(q->last.value[k],a->value[k],bytes);
        if(types10[k]==20)mg.UniformMatrix4fv(q->loc[k],1,0,a->value[k]);
        else if(types10[k]==4)mg.Uniform4fv(q->loc[k],1,a->value[k]);
        else mg.Uniform3fv(q->loc[k],1,a->value[k]);
    }
    q->valid=1;
}