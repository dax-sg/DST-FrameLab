/* Immutable vertex/index data only. A renderer can be enabled after uploads.
 * Lazily snapshot the first use, never keep engine pointers or mapped ranges.
 * Pooled and changing buffers are intentionally left with the original draw.
 */
#include "r3_quad.h"
static unsigned r3_resident(const R3Stream *s) {
    return s->quads ? (s->size/96u)*64u : s->size;
}
static void r3_read_range(unsigned char *dst,const R3Stream *s,size_t start,size_t size) {
    if(s->quads)fl_quad_range(dst,s->bytes,start,size);
    else memcpy(dst,s->bytes+start,size);
}
static void r3_drop_stream(R3Renderer *r,R3Stream *b,int why){
    if(!b->bytes)return;
    ++r->geometry_epoch;
    r->used-=r3_resident(b);free(b->bytes);memset(b,0,sizeof(*b));
    R3_SET(R3_MEM,r->used);
    if(why>=0)R3_INC(why);
}
static R3Stream *r3_bucket(R3Renderer *r,unsigned id) {
    _Static_assert(R3_INPUTS==16384,"4-way source cache bucket count");
    return r->sources+(((id*2654435761u)>>20)*4u);
}
static void r3_invalidate(R3Renderer *r,unsigned id){
    R3Stream *b=r3_bucket(r,id);
    for(int i=0;i<4;i++)if(b[i].id==id)r3_drop_stream(r,b+i,R3_DIRTY);
}
static void r3_reap(R3Renderer *r){
    if(r->clock_ms<r->reap_ms)return;
    r->reap_ms=r->clock_ms+50;
    for(int i=0;i<8;i++){
        R3Stream *s=r->sources+(r->hand++%(unsigned)R3_INPUTS);
        if(s->bytes&&r->clock_ms-s->tick>=60000)r3_drop_stream(r,s,R3_EVICTS);
    }
}
static void r3_release_sources(R3Renderer *r){
    for(unsigned i=0;i<R3_INPUTS;i++)r3_drop_stream(r,r->sources+i,-1);
}
static int r3_room(R3Renderer *r,R3Stream *slot,unsigned bytes){
    if(!bytes||bytes>4*1024*1024)return 0;
    if(slot->bytes)r3_drop_stream(r,slot,R3_EVICTS);
    unsigned limit=r->es2?R3_ES2_BYTES:R3_INPUT_BYTES;
    while(r->used>limit-bytes){
        R3Stream *old=NULL;
        /* Coldest in a rotating sample. Keep upload work bounded even
           when a map streams thousands of non-animation resources. */
        for(unsigned i=0;i<R3_INPUTS;i++){
            R3Stream *s=r->sources+(r->evict_at++%(unsigned)R3_INPUTS);
            if(s->bytes&&(!old||s->order<old->order))old=s;
            if(old&&i>=63)break;
        }
        if(!old)return 0;
        r3_drop_stream(r,old,R3_EVICTS);
    }
    return 1;
}
static R3Stream *r3_source(R3Renderer *r,unsigned id){
    if(!id)return NULL;
    R3Stream *set=r3_bucket(r,id),*choice=set;
    for(int i=0;i<4;i++){
        R3Stream *s=set+i;
        if(s->id==id&&s->bytes){
            if(r->clock_ms-s->tick>=60000){r3_drop_stream(r,s,R3_EVICTS);choice=s;break;}
            s->tick=r->clock_ms;s->order=++r->access;R3_INC(R3_HITS);return s;
        }
        if(!s->bytes||s->order<choice->order)choice=s;
    }
    R3_INC(R3_MISSES);
    if(r->es2){
        /* Bounded diagnostics, never request a readback or rebind a buffer. */
        static unsigned reports;
        if(reports<4){
            ++reports;
            int t=id==(unsigned)r->element?R3_INDEX:R3_ARRAY;
            int bound=0,len=0,usage=0;
            r3g.GetIntegerv(t==R3_ARRAY?0x8894:0x8895,&bound);
            if(bound==(int)id){
                r3g.GetBufferParameteriv(t,0x8764,&len);
                r3g.GetBufferParameteriv(t,0x8765,&usage);
            }
            fl_log("R3 ES2 passthrough id=%u bind=%d target=%x bytes=%d usage=%x ram=%u",
                   id,bound,t,len,usage,r->used);
        }
        return NULL;
    }
    int prev=0,len=0,mapped=0,usage=0;
    r3g.GetIntegerv(0x8f36,&prev);
    r3g.BindBuffer(0x8f36,id);
    r3g.GetBufferParameteriv(0x8f36,0x8764,&len);
    r3g.GetBufferParameteriv(0x8f36,0x8765,&usage);
    r3g.GetBufferParameteriv(0x8f36,0x88bc,&mapped);
    unsigned char *data=NULL;
    if(!mapped&&usage==0x88e4&&len>0&&r3_room(r,choice,(unsigned)len)){
        data=(unsigned char*)malloc((size_t)len);
        if(data){
            const void *src=r3g.MapBufferRange(0x8f36,0,len,1u);
            if(src)memcpy(data,src,(size_t)len);
            if(!src||!r3g.UnmapBuffer(0x8f36)){free(data);data=NULL;}
        }
    }
    r3g.BindBuffer(0x8f36,(unsigned)prev);
    if(!data)return NULL;
    *choice=(R3Stream){id,(unsigned)len,0,r->clock_ms,++r->access,data};
    r->used+=(unsigned)len;R3_SET(R3_MEM,r->used);R3_INC(R3_CAPTURES);
    return choice;
}
static unsigned r3_index(const unsigned char *p,int width,unsigned i){
    if(!p)return i;
    if(width==2){uint16_t v;memcpy(&v,p+2*i,2);return v==65535u?UINT32_MAX:v;}
    if(width==4){uint32_t v;memcpy(&v,p+4*i,4);return v;}
    return p[i]==255u?UINT32_MAX:p[i];
}
/* A rejected packet only touched unused tail space. The queue counters and
 * all GL bindings are still the previous, committed batch. */
static int r3_unpack(R3Vertex *to,const R3Stream *s,size_t start,
                     const unsigned char *ind,int iw,unsigned count,int strip,int skin,
                     const uint16_t key[4],unsigned *bones) {
    if(start>s->size)return 0;
    const size_t available=(s->size-start)/16u;
    unsigned max_bones=0;
    for(unsigned k=0;k<count;k++){
        unsigned at=k;
        if(strip){
            unsigned tri=k/3u,corner=k%3u;
            at=tri+((tri&1u)&&corner<2u?1u-corner:corner);
        }
        unsigned idx=r3_index(ind,iw,at);
        if(idx>=available)return 0;
        R3Vertex *v=to+k;
        if(!s->quads)memcpy(v->xyuv,s->bytes+start+16ull*idx,16);
        else if(!(start&15u))memcpy(v->xyuv,s->bytes+fl_quad_at(start/16u+idx),16);
        else fl_quad_range((unsigned char *)v->xyuv,s->bytes,start+16ull*idx,16);
        memcpy(v->key,key,8);
        if(skin){
            float raw=(v->xyuv[3]+.5f)*.5f;
            if(!(raw>=0.f&&raw<32.f))return 0;
            unsigned used=((unsigned)raw+1u)*2u;
            if(used>max_bones)max_bones=used;
        }
    }
    *bones=max_bones;
    return 1;
}
static int r3_fill_source(R3Renderer *r,const R3Original *o,unsigned output,
                   const uint16_t tag[4],unsigned *bones){
    int iw=o->type==0x1403?2:o->type==0x1405?4:o->type==0x1401?1:0;
    if(r->es2&&iw==4)return 0;
    if(o->indices&&(!iw||o->index_offset%(unsigned)iw))return 0;
    /* Loading a second buffer can evict the first. Copy just the referenced
       index range before looking up a vertex buffer, including hash collisions. */
    unsigned char *indexed=NULL;
    if(o->indices){
        R3Stream *ib=r3_source(r,o->indices);
        size_t size=(size_t)o->count*iw;
        if(!ib||o->index_offset>ib->size||size>ib->size-o->index_offset)return 0;
        indexed=r->indices;
        r3_read_range(indexed,ib,o->index_offset,size);
    }
    R3Stream *vb=r3_source(r,o->source);
    if(!vb||o->vertex_offset>vb->size||o->first<0)return 0;
    uint64_t start=o->vertex_offset+(uint64_t)o->first*16;
    if(start<o->vertex_offset||start>vb->size)return 0;
    return r3_unpack(r->q.vertices+r->q.verts,vb,(size_t)start,
                    indexed,iw,output,o->mode==5,r->shader->skin,tag,bones);
}
