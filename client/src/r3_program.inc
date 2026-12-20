/* Derive variants from the two shaders already attached by the game. We
 * distribute neither game shaders nor another mod's renderer. Fingerprints
 * cover the two stock bodies per pass, including conditional branches.
 */
static const char *const r3_fields[R3_FIELDS]={
    "MatrixP","MatrixV","pv","TIMEPARAMS","FLOAT_PARAMS","LIGHTMAP_WORLD_EXTENTS",
    "OCEAN_WORLD_EXTENTS","OCEAN_BLEND_PARAMS","MatrixW","PARAMS","COLOUR_XFORM","fastanim_bones[0]"
};
static const int r3_width[R3_FIELDS]={16,16,16,4,3,4,4,4,16,3,16,4};
static const char *r3_field(const R3Program *s,int k){
    return k==R3_WORLD&&s->skin?"fastanim_xform":r3_fields[k];
}
static unsigned r3_fingerprint(const char *p){
    uint32_t v=2166136261u;
    for(;*p;p++)if((unsigned char)*p>32)v=(v^(unsigned char)*p)*16777619u;
    return v;
}
static int r3_layout(const char *src,int pixel,int bloom,int skin) {
    const char *body=strstr(src,pixel?"#if defined( GL_ES )":"#ifdef SKINNED");
    if(!body||body-src>1024)return 0;
    const char *sk=strstr(src,"#define SKINNED");
    if((sk&&sk<body)!=skin)return 0;
    unsigned expected=pixel?(bloom?0x5fe7be17u:0xfb7d6a8cu):(bloom?0xefa65f60u:0x4dd49610u);
    unsigned got=r3_fingerprint(body);
    if(got!=expected){
        static unsigned mismatch;
        if(mismatch++<4)fl_log("R3 unknown stage=%d bloom=%d hash=%08x",pixel,bloom,got);
        return 0;
    }
    return 1;
}
#define R3_TEXT_MAX 32768
static int r3_replace(char *buf,const char *find,const char *put) {
    size_t n=strlen(find),m=strlen(put),len=strlen(buf);
    char *at=buf;int count=0;
    while((at=strstr(at,find))!=NULL){
        if(len-n+m>=R3_TEXT_MAX)return 0;
        memmove(at+m,at+n,len-(size_t)(at-buf)-n+1);
        memcpy(at,put,m);at+=m;len=len-n+m;count++;
    }
    return count;
}
static int r3_append(char *out,size_t size,const char *fmt,...){
    size_t head=strlen(out);
    if(head>=size)return 0;
    va_list ap;va_start(ap,fmt);
    int n=vsnprintf(out+head,size-head,fmt,ap);
    va_end(ap);
    return n>=0&&(size_t)n<size-head;
}
static int r3_vertex_shader(char *text,const R3Program *s){
    char begin[512];
    snprintf(begin,sizeof(begin),
        "attribute highp vec4 flTag;\nvarying mediump vec3 flIndex;\n"
        "uniform highp mat4 flPose[%d];\n#ifdef SKINNED",s->pose_limit);
    char bones[96];
    snprintf(bones,sizeof(bones),"uniform vec4 fastanim_bones[%d];",s->bone_limit);
    /* The vertex attributes of each triangle use the same three discrete
       indices. Keep all original pose, projection, wave and UV arithmetic. */
    const char *head=strstr(text,"#ifdef SKINNED");
    if(!head)return 0;
    size_t prefix=(size_t)(head-text),tail=strlen(head);
    if(prefix+strlen(begin)+tail>=R3_TEXT_MAX)return 0;
    const size_t skip=sizeof("#ifdef SKINNED")-1;
    memmove(text+prefix+strlen(begin),text+prefix+skip,tail-skip+1);
    memcpy(text+prefix,begin,strlen(begin));
    return r3_replace(text,"uniform mat4 MatrixW;","\n#define MatrixW flPose[int(flTag.x)]\n")==1 &&
        r3_replace(text,"uniform mat4 fastanim_xform;","\n#define fastanim_xform flPose[int(flTag.x)]\n")==1 &&
        r3_replace(text,"uniform vec4 fastanim_bones[64];",bones)==1 &&
        r3_replace(text,"int matrix_index = int(boneIndex);",
            "int matrix_index=int(boneIndex)+int(floor(flTag.y/16.0));")==1 &&
        r3_replace(text,"void main()","void flOriginalVertex()")==1 &&
        r3_append(text,R3_TEXT_MAX,"\nvoid main(){flIndex=vec3(mod(flTag.y,16.0),flTag.zw);flOriginalVertex();}\n");
}
static int r3_pixel_shader(char *text,const R3Program *s,int slots){
    const int mats=s->mat_limit?s->mat_limit:R3_MATS;
    if(slots<2||slots>R3_PAGES)return 0;
    char helper[6144]={0};
    if(!r3_append(helper,sizeof(helper),
        "\nvarying mediump vec3 flIndex;\nuniform sampler2D flAtlas[%d];\n"
        "vec4 flSample(vec2 uv, float which){\n",slots))return 0;
    for(int j=0;j<slots-1;j++)if(!r3_append(helper,sizeof(helper),
        "if(which<%d.5)return texture2D(flAtlas[%d],uv);\n",j,j))return 0;
    if(!r3_append(helper,sizeof(helper),"return texture2D(flAtlas[%d],uv);}\n",slots-1))return 0;
    if(!s->bloom){
        if(!r3_replace(text,"uniform sampler2D SAMPLER[5];",
                 "uniform sampler2D flLight;\nuniform sampler2D flOcean;") ||
           !r3_replace(text,"SAMPLER[3]","flLight")||!r3_replace(text,"SAMPLER[4]","flOcean")||
           !r3_replace(text,"uniform mat4 COLOUR_XFORM;","")||!r3_replace(text,"uniform vec3 PARAMS;",""))return 0;
        /* ES 2 style fragment compilers require constant subscripts. */
        for(int b=0;b<2;b++){
            const char *type=b?"mat4":"vec3",*name=b?"flColour":"flParams";
            if(!r3_append(helper,sizeof(helper),"uniform %s %s[%d];\n%s get_%s(){\n",
                          type,name,mats,type,name))return 0;
            for(int j=0;j<mats-1;j++)if(!r3_append(helper,sizeof(helper),
               "if(flIndex.x<%d.5)return %s[%d];\n",j,name,j))return 0;
            if(!r3_append(helper,sizeof(helper),"return %s[%d];}\n#define %s get_%s()\n",
                 name,mats-1,b?"COLOUR_XFORM":"PARAMS",name))return 0;
        }
    }else if(!r3_replace(text,"uniform sampler2D SAMPLER[2];",""))return 0;
    if(!r3_append(helper,sizeof(helper),"void main()"))return 0;
    return r3_replace(text,"texture2D( SAMPLER[0], PS_TEXCOORD.xy )","flSample(PS_TEXCOORD.xy,flIndex.y)")>0&&
           r3_replace(text,"texture2D( SAMPLER[1], PS_TEXCOORD.xy )","flSample(PS_TEXCOORD.xy,flIndex.z)")>0&&
           r3_replace(text,"void main()",helper)==1;
}
static unsigned r3_compile(unsigned which,const char *source) {
    unsigned shader=r3g.CreateShader(which);
    if(!shader)return 0;
    r3g.ShaderSource(shader,1,&source,NULL);r3g.CompileShader(shader);
    int ok=0;r3g.GetShaderiv(shader,0x8b81,&ok);
    if(ok)return shader;
    char msg[384]={0};r3g.GetShaderInfoLog(shader,sizeof(msg)-1,NULL,msg);
    fl_log("R3 stage %x: %s",which,msg);
    r3g.DeleteShader(shader);return 0;
}
static int r3_link(R3Renderer *r,R3Program *s){
    int count=0;unsigned objects[2]={0},pair[2]={0};
    r3g.GetAttachedShaders(s->id,2,&count,objects);
    if(count!=2)return 0;
    char *text=(char*)malloc(R3_TEXT_MAX);
    if(!text)return 0;
    for(int i=0;i<2;i++){
        int ty=0,len=0;
        r3g.GetShaderiv(objects[i],0x8b4f,&ty);
        if(ty!=R3_VERTEX&&ty!=R3_PIXEL)break;
        int pix=ty==R3_PIXEL;
        if(pair[pix])break;
        r3g.GetShaderSource(objects[i],R3_TEXT_MAX,&len,text);
        if(len<=0||len>=R3_TEXT_MAX-1||!r3_layout(text,pix,s->bloom,s->skin))break;
        if(!(pix?r3_pixel_shader(text,s,r->slots):r3_vertex_shader(text,s)))break;
        pair[pix]=r3_compile((unsigned)ty,text);
        if(!pair[pix])break;
    }
    free(text);
    unsigned p=0;
    if(pair[0]&&pair[1]){
        p=r3g.CreateProgram();
        if(p){
            r3g.AttachShader(p,pair[0]);r3g.AttachShader(p,pair[1]);
            r3g.BindAttribLocation(p,0,"POS2D_UV");
            r3g.BindAttribLocation(p,1,"flTag");r3g.LinkProgram(p);
        }
    }
    for(int j=0;j<2;j++)if(pair[j])r3g.DeleteShader(pair[j]);
    if(!p)return 0;
    int ok=0;r3g.GetProgramiv(p,0x8b82,&ok);
    if(!ok){
        char msg[384]={0};r3g.GetProgramInfoLog(p,sizeof(msg)-1,NULL,msg);
        fl_log("R3 link: %s",msg);r3g.DeleteProgram(p);return 0;
    }
    for(int k=0;k<R3_FIELDS;k++){
        const char *name=k==R3_WORLD?"flPose[0]":k==R3_PARAMS?"flParams[0]":
                         k==R3_COLOUR?"flColour[0]":r3_field(s,k);
        s->to[k]=r3g.GetUniformLocation(p,name);
        if(s->loc[k]>=0&&s->to[k]<0){r3g.DeleteProgram(p);return 0;}
    }
    s->page=r3g.GetUniformLocation(p,"flAtlas[0]");
    s->light=r3g.GetUniformLocation(p,"flLight");s->ocean=r3g.GetUniformLocation(p,"flOcean");
    if(s->page<0||(!s->bloom&&(s->light<0||s->ocean<0))||
       r3g.GetAttribLocation(p,"flTag")!=1||r3g.GetAttribLocation(p,"POS2D_UV")!=0){
        r3g.DeleteProgram(p);return 0;
    }
    s->linked=p;
    return 1;
}
static int r3_read_uniforms(R3Renderer *r,R3Program *s){
    for(int k=0;k<R3_BONES;k++)if(s->loc[k]>=0)r3g.GetUniformfv(s->id,s->loc[k],s->value[k]);
    if(s->skin)for(int i=0;i<64;i++)r3g.GetUniformfv(s->id,s->loc[R3_BONES]+i,s->bone[i]);
    for(int i=0;i<(s->bloom?2:5);i++){
        char field[24];snprintf(field,sizeof(field),"SAMPLER[%d]",i);
        int at=r3g.GetUniformLocation(s->id,field);
        if(at<0)return 0;
        int tex=0;r3g.GetUniformiv(s->id,at,&tex);
        if(tex<0||tex>=r->max_units||tex>=5)return 0;
        s->sampler_loc[i]=at;s->sampler[i]=tex;
    }
    return 1;
}
static int r3_identify(R3Renderer *r,R3Program *s){
    int attrs=0,n=0,limit=0;
    r3g.GetProgramiv(s->id,0x8b89,&attrs);r3g.GetProgramiv(s->id,0x8b86,&n);
    if(attrs!=1||(n!=4&&n!=10&&n!=11)||r3g.GetAttribLocation(s->id,"POS2D_UV")!=0)return 0;
    s->bloom=n==4;
    for(int k=0;k<R3_FIELDS;k++)s->loc[k]=r3g.GetUniformLocation(s->id,r3_fields[k]);
    s->skin=s->loc[R3_PV]>=0;
    if(s->skin)s->loc[R3_WORLD]=r3g.GetUniformLocation(s->id,"fastanim_xform");
    if(s->loc[R3_WORLD]<0||(s->skin?s->loc[R3_BONES]<0:s->loc[R3_P]<0||s->loc[R3_V]<0))return 0;
    if(!s->bloom&&(s->loc[R3_PARAMS]<0||s->loc[R3_COLOUR]<0||s->loc[R3_LIGHT]<0||
                    s->loc[R3_OCEAN]<0||s->loc[R3_BLEND]<0||s->loc[R3_FLOAT]<0))return 0;
    int seen=0;
    for(int j=0;j<n;j++){
        char name[96]={0};int size=0;unsigned type=0;
        r3g.GetActiveUniform(s->id,j,sizeof(name),NULL,&size,&type,name);
        if(!strcmp(name,"SAMPLER[0]")||!strcmp(name,"SAMPLER")){
            if(size!=(s->bloom?2:5)||type!=0x8b5e)return 0;
            continue;
        }
        int k=0;while(k<R3_FIELDS&&strcmp(name,r3_field(s,k)))k++;
        if(k>=R3_FIELDS||s->loc[k]<0||size!=(k==R3_BONES?64:1)||
           type!=(r3_width[k]==16?0x8b5cu:r3_width[k]==3?0x8b51u:0x8b52u))return 0;
        if(k==R3_BONES&&r3g.GetUniformLocation(s->id,"fastanim_bones[63]")!=s->loc[k]+63)return 0;
        seen++;
    }
    if(seen!=n-1||!r3_read_uniforms(r,s))return 0;
    r3g.GetIntegerv(0x8dfb,&limit);
    if(limit<(r->es2?128:256))return 0;
    s->mat_limit=r->es2?2:R3_MATS;
    s->pose_limit=r->es2?8:(s->skin?24:(limit>=288?R3_CALLS:48));
    s->bone_limit=limit-24-s->pose_limit*4;
    if(s->bone_limit>R3_BONE_VECTORS)s->bone_limit=R3_BONE_VECTORS;
    if(!s->skin)s->bone_limit=64;
    if(!r3_link(r,s)){R3_INC(R3_SHADERFAIL);return 0;}
    fl_log("R3 variant skin=%d bloom=%d slots=%d",s->skin,s->bloom,r->slots);
    return 1;
}
static void r3_forget(R3Program *p){
    if(p->linked)r3g.DeleteProgram(p->linked);
    memset(p,0,sizeof(*p));
}
static R3Program *r3_program(R3Renderer *r){
    if(r->program<=0)return NULL;
    if(r->shader)return r->shader->ready>0?r->shader:NULL;
    R3Program *s=&r->known[(unsigned)r->program%R3_PROGS];
    if(s->id!=(unsigned)r->program){
        r3_forget(s);s->id=(unsigned)r->program;
        s->ready=r3_identify(r,s)?1:-1;
    }
    r->shader=s;
    return s->ready>0?s:NULL;
}
/* A program change never carries a queued draw across programs. */
static void r3_note_uniform(R3Renderer *r,int loc,int n,int width,const float *value){
    if(loc<0||r->program<=0||!n)return;
    R3Program *s=&r->known[(unsigned)r->program%R3_PROGS];
    if(s->id!=(unsigned)r->program||s->ready<1)return;
    if(value&&n>0){
        if(s->skin&&width==4&&loc>=s->loc[R3_BONES]&&loc-s->loc[R3_BONES]<64&&
           n<=64-(loc-s->loc[R3_BONES])){
            memcpy(s->bone[loc-s->loc[R3_BONES]],value,(size_t)n*16);return;
        }
        for(int k=0;k<R3_BONES;k++)if(loc==s->loc[k]&&width==r3_width[k]&&n==1){
            if(k<R3_WORLD&&r->q.calls&&memcmp(s->value[k],value,(size_t)width*4))r3_flush(r,R3_STATE);
            memcpy(s->value[k],value,(size_t)width*4);return;
        }
    }
    r3_flush(r,R3_STATE);r->shader=NULL;s->ready=-1;
}
