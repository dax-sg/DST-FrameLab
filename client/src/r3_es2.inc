/* GLES 2.0 path. Do not require a VAO, a copy-buffer binding or a GPU map.
 * Only complete STATIC_DRAW uploads observed in this context are eligible.
 * Buffers uploaded before observation remain on the original draw path. */
typedef struct R3Attribute {
    int enabled,size,type,normalized,stride,buffer;
    void *pointer;
} R3Attribute;
typedef struct R3SavedAttributes { R3Attribute attrib[2]; int element; } R3SavedAttributes;
static void r3_es2_save(R3SavedAttributes *save) {
    r3g.GetIntegerv(0x8895,&save->element);
    for (unsigned i=0;i<2;i++) {
        R3Attribute *a=&save->attrib[i];
        r3g.GetVertexAttribiv(i,0x8622,&a->enabled);
        r3g.GetVertexAttribiv(i,0x8623,&a->size);
        r3g.GetVertexAttribiv(i,0x8624,&a->stride);
        r3g.GetVertexAttribiv(i,0x8625,&a->type);
        r3g.GetVertexAttribiv(i,0x886a,&a->normalized);
        r3g.GetVertexAttribiv(i,0x889f,&a->buffer);
        r3g.GetVertexAttribPointerv(i,0x8645,&a->pointer);
        /* DST ANGLE 1.0.0.2249 reports size 0 for untouched disabled slots.
         * GLES default is 4 and passing zero to VertexAttribPointer is invalid. */
        if (!a->size && !a->enabled && !a->buffer && !a->pointer && a->type==0x1406)
            a->size=4;
    }
}
static void r3_es2_restore(const R3SavedAttributes *save) {
    for (unsigned i=0;i<2;i++) {
        const R3Attribute *a=&save->attrib[i];
        r3g.BindBuffer(R3_ARRAY,(unsigned)a->buffer);
        r3g.VertexAttribPointer(i,a->size,(unsigned)a->type,(unsigned char)a->normalized,
                                a->stride,a->pointer);
        if (a->enabled) r3g.EnableVertexAttribArray(i);
        else r3g.DisableVertexAttribArray(i);
    }
    r3g.BindBuffer(R3_INDEX,(unsigned)save->element);
}
/* Reject non-XYUV streams (e.g. the map mesh) before they can displace
 * the animation builds loaded earlier. Rejection always means stock draw.
 * Vertex data remains bit-exact. No reconstructed positions, indices or UVs. */
static int r3_xyuv_candidate(intptr_t n,const void *p) {
    if (n<48 || (n&15))return 0;
    for(int j=0;j<3;j++) {
        float v[4];
        memcpy(v,(const unsigned char *)p+16*j,16);
        if (!(v[0]>=-100000 && v[0]<=100000 && v[1]>=-100000 && v[1]<=100000 &&
            v[2]>=-65 && v[2]<=65 && v[3]>=-65 && v[3]<=65))return 0;
    }
    return 1;
}
static void r3_es2_capture(R3Renderer *r,unsigned id,intptr_t size,const void *p,unsigned usage,unsigned target) {
    if (!id || !p || usage!=0x88e4 || size<=0 || size>4*1024*1024) return;
    R3Stream *set=r3_bucket(r,id),*slot=set;
    for (int i=0;i<4;i++) {
        if (!set[i].bytes) { slot=set+i;break; }
        if (set[i].order<slot->order) slot=set+i;
    }
    const unsigned char *source=(const unsigned char*)p;
    unsigned pack=target==R3_ARRAY && fl_quad_exact(source,(size_t)size);
    unsigned stored=pack ? (unsigned)(size/96)*64u : (unsigned)size;
    if (!r3_room(r,slot,stored))return;
    unsigned char *copy=(unsigned char*)malloc(stored);
    if (!copy)return;
    if(pack)fl_quad_pack(copy,source,(size_t)size);
    else memcpy(copy,source,stored);
    *slot=(R3Stream){id,(unsigned)size,pack,r->clock_ms,++r->access,copy};
    r->used+=stored;R3_SET(R3_MEM,r->used);R3_INC(R3_CAPTURES);
}
