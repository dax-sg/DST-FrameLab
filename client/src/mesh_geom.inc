/* Mesh cache belongs only to the current renderer. No other memory is written. */
#define MX_GCAP 256
#define MX_BYTES (16*1024*1024)
typedef struct MxGeometry {
    unsigned vao,buf,source,handle,nv,m,base,vert;
    uintptr_t asset;
    uint64_t touched,ordinal;
    unsigned revision;
    uint32_t pairs[MX_MAX][2];
} MxGeometry;
static MxGeometry mx_geometries[MX_GCAP];
static unsigned mx_used,mx_bytes;
static uint64_t mx_order,mx_next_reap;
static unsigned mx_hand,mx_revisions[1024];
static unsigned mx_revision(unsigned vbo) {
    return __atomic_load_n(&mx_revisions[vbo&1023],__ATOMIC_ACQUIRE);
}
/* A collision can invalidate an extra entry, never keep an older upload alive. */
static void mx_uploaded(unsigned vbo) {
    if (vbo) __atomic_add_fetch(&mx_revisions[vbo&1023],1,__ATOMIC_RELEASE);
}
static void mx_discard(MxGeometry *g,unsigned reason){
    if(!g->vao)return;
    mg.DeleteVertexArrays(1,&g->vao);
    mg.DeleteBuffers(1,&g->buf);
    mx_used--;mx_bytes-=g->vert*20u;
    memset(g,0,sizeof(*g));
    MCNT(reason);
}
static void mx_reap(uint64_t now){
    if(now<mx_next_reap)return;
    mx_next_reap=now+50;
    for(unsigned j=0;j<8;j++){
        MxGeometry *g=mx_geometries+(mx_hand++&(MX_GCAP-1));
        if(!g->vao)continue;
        if(mx_revision(g->source)!=g->revision)mx_discard(g,10);
        else if(now-g->touched>=60000)mx_discard(g,9);
    }
}
static MxGeometry *mx_oldest(MxGeometry *set,unsigned count){
    MxGeometry *old=set;
    for(unsigned i=0;i<count;i++){
        MxGeometry *g=set+i;
        if(!g->vao)return g;
        if(g->ordinal<old->ordinal)old=g;
    }
    return old;
}
/* Four independent ways keep lookup bounded even when every slot is occupied. */
static int mx_reserve(MxGeometry *g,unsigned need){
    if(need>MX_BYTES)return 0;
    if(g->vao)mx_discard(g,8);
    while(mx_bytes>MX_BYTES-need){
        MxGeometry *old=NULL;
        for(unsigned i=0;i<MX_GCAP;i++){
            MxGeometry *q=mx_geometries+i;
            if(q->vao&&(!old||q->ordinal<old->ordinal))old=q;
        }
        if(!old)return 0;
        mx_discard(old,8);
    }
    return 1;
}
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
    uint64_t now=GetTickCount64();
    mx_reap(now);
    MxGeometry *set=mx_geometries+(((h^(h>>16))&(MX_GCAP/4-1))*4);
    unsigned revision=mx_revision(vb);
    for(unsigned iter=0;iter<4;iter++){
        MxGeometry *q=set+iter;
        if(!q->vao)continue;
        if(mx_revision(q->source)!=q->revision){mx_discard(q,10);continue;}
        if(now-q->touched>=60000){mx_discard(q,9);continue;}
        if(q->asset!=build||q->source!=vb||q->handle!=ref||q->m!=count||q->base!=base||q->nv!=b->nv||q->vert!=vert)continue;
        unsigned k=0;
        for(;k<count;k++)if(q->pairs[k][0]!=b->v[base+k].offset||q->pairs[k][1]!=b->v[base+k].length)break;
        if(k==count){q->ordinal=++mx_order;q->touched=now;MCNT(23);return q;}
    }
    MxGeometry *g=mx_oldest(set,4);
    int offset=0;
    if(!mx_buffer_ok((int)vb,b,&offset)){MCNT(25);return NULL;}
    int prior=0;
    mg.GetIntegerv(0x8f37,&prior);
    if(mg.GetError())return NULL;
    unsigned vao=0,buf=0;
    mg.GenVertexArrays(1,&vao);mg.GenBuffers(1,&buf);
    if(!vao||!buf||mg.GetError()||!mx_reserve(g,vert*20u)){
        if(vao)mg.DeleteVertexArrays(1,&vao);
        if(buf)mg.DeleteBuffers(1,&buf);
        MCNT(24);return NULL;
    }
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
    g->touched=now;g->ordinal=++mx_order;g->revision=revision;
    g->m=count;g->vert=vert;g->asset=build;g->base=base;
    g->nv=b->nv;g->source=vb;g->handle=ref;g->vao=vao;g->buf=buf;
    mx_used++;mx_bytes+=vert*20;
    MCNT(22);MADD(27,vert*20);
    return g;
}