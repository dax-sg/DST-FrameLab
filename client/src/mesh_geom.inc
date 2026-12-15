/* Mesh cache belongs only to the current renderer. No other memory is written. */
#define MX_GCAP 256
#define MX_BYTES (16*1024*1024)
typedef struct MxGeometry {
    unsigned vao,buf,source,handle,nv,m,base,vert;
    uintptr_t asset;
    uint32_t pairs[MX_MAX][2];
} MxGeometry;
static MxGeometry mx_geometries[MX_GCAP];
static unsigned mx_used,mx_bytes;
static int mx_buffer_ok(int bound,const MxBatch *b,int *offset){
    int active=0,size=0,type=0,stride=0,vbo=0,bytes=0,mapped=0,divisor=0;
    void *p=NULL;
    mg.GetVertexAttribiv(0,0x8622,&active);
    mg.GetVertexAttribiv(0,0x8623,&size);
    mg.GetVertexAttribiv(0,0x8624,&stride);
    mg.GetVertexAttribiv(0,0x8625,&type);
    mg.GetVertexAttribiv(0,0x889f,&vbo);
    mg.GetVertexAttribiv(0,0x88fe,&divisor);
    mg.GetVertexAttribPointerv(0,0x8645,&p);
    if(!active||size!=4||type!=0x1406||stride!=16||!vbo||vbo!=bound||divisor)return 0;
    mg.GetBufferParameteriv(0x8892,0x8764,&bytes);
    mg.GetBufferParameteriv(0x8892,0x88bc,&mapped);
    if(bytes<=0||mapped||(uintptr_t)p>=(uintptr_t)bytes||((uintptr_t)p&3))return 0;
    if(b->nv>((uintptr_t)bytes-(uintptr_t)p)/16)return 0;
    *offset=(int)(uintptr_t)p;
    return !mg.GetError();
}
static MxGeometry *mx_mesh(const MxBatch *b,uintptr_t build,unsigned vb,unsigned orig,unsigned base){
    if(!vb||base>=b->m||b->m>MX_MAX)return NULL;
    unsigned count=b->m-base,ref=MX_U(build,128);
    uint32_t h=(vb+7*ref+3*b->nv)*223920121u+count,vert=0;
    for(unsigned i=base;i<b->m;i++){
        h=(h^b->v[i].offset)*16777619u+b->v[i].length;
        vert+=b->v[i].length;
    }
    if(vert<3||vert>8192||vert%3)return NULL;
    MxGeometry *g=NULL;
    for(unsigned iter=0;iter<MX_GCAP;iter++){
        MxGeometry *q=mx_geometries+((h+iter)&(MX_GCAP-1));
        if(!q->vao){g=q;break;}
        if(q->asset!=build||q->source!=vb||q->handle!=ref||q->m!=count||q->base!=base||q->nv!=b->nv||q->vert!=vert)continue;
        unsigned k=0;
        for(;k<count;k++)if(q->pairs[k][0]!=b->v[base+k].offset||q->pairs[k][1]!=b->v[base+k].length)break;
        if(k==count){MCNT(23);return q;}
    }
    if(!g||mx_used>=MX_GCAP||mx_bytes+vert*20>MX_BYTES){MCNT(24);return NULL;}
    int offset=0;
    if(!mx_buffer_ok((int)vb,b,&offset)){MCNT(25);return NULL;}
    int prior=0;
    mg.GetIntegerv(0x8f37,&prior);
    if(mg.GetError())return NULL;
    unsigned vao=0,buf=0;
    mg.GenVertexArrays(1,&vao);mg.GenBuffers(1,&buf);
    if(!vao||!buf||mg.GetError())return NULL;
    mg.BindBuffer(0x8f37,buf);
    mg.BufferData(0x8f37,(intptr_t)vert*20,NULL,0x88e4);
    unsigned pos=0;
    static float id[8192];
    for(unsigned j=0;j<count;j++){
        unsigned off=b->v[base+j].offset,n=b->v[base+j].length;
        g->pairs[j][0]=off;g->pairs[j][1]=n;
        mg.CopyBufferSubData(0x8892,0x8f37,offset+(intptr_t)off*16,(intptr_t)pos*16,(intptr_t)n*16);
        for(unsigned k=0;k<n;k++)id[pos+k]=(float)j;
        pos+=n;
    }
    mg.BufferSubData(0x8f37,(intptr_t)vert*16,(intptr_t)vert*4,id);
    mg.BindBuffer(0x8f37,(unsigned)prior);
    mg.BindVertexArray(vao);
    mg.BindBuffer(0x8892,buf);
    mg.VertexAttribPointer(0,4,0x1406,0,16,NULL);
    mg.EnableVertexAttribArray(0);
    mg.VertexAttribPointer(1,1,0x1406,0,4,(const void*)((uintptr_t)vert*16));
    mg.EnableVertexAttribArray(1);
    mg.BindBuffer(0x8892,vb);
    mg.BindVertexArray(orig);
    if(mg.GetError()){
        MCNT(26);
        mg.DeleteVertexArrays(1,&vao);mg.DeleteBuffers(1,&buf);
        return NULL;
    }
    g->m=count;g->vert=vert;g->asset=build;g->base=base;
    g->nv=b->nv;g->source=vb;g->handle=ref;g->vao=vao;g->buf=buf;
    mx_used++;mx_bytes+=vert*20;
    MCNT(22);MADD(27,vert*20);
    return g;
}