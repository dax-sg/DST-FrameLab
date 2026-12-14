/* Build 765779 uses a different order for ties from the stable radix sort.
 * Compare nonnegative float representations. If a pair is not clearly
 * separated, delegate the query to the engine. No distance, position, tag or
 * time step is changed. A few ULPs also cover alternate evaluation orders. */
FL_GLOBAL uint64_t fl_order_native;
static inline int fl_needs_game_order(const SjSrvFindEntItem *items,size_t n) {
    if(n<2)return 0;
    uint32_t prev;
    memcpy(&prev,&items[0].dist2,4);
    if(prev>=0x7f800000u)return 1;
    for(size_t i=1;i<n;i++) {
        uint32_t next;
        memcpy(&next,&items[i].dist2,4);
        if(next>=0x7f800000u || next<=prev+8u)return 1;
        prev=next;
    }
    return 0;
}

/* Learn only the choice of algorithm, never the result or the order itself.
 * A collision routes one extra request through the real engine. Queries that
 * often encounter ties can therefore avoid paying for two searches every time.
 * Reassess after a short run even when the query is exactly repeated. */
typedef struct FlOrderChoice { uint32_t key; uint8_t uses; } FlOrderChoice;
static FlOrderChoice fl_order_choices[16];
static inline uint32_t fl_query_shape(float x,float y,float z,float radius,
    const uint32_t *must,int nm,const uint32_t *cant,int nc,const uint32_t *oneof,int no) {
    uint32_t px,py,pz,rad;
    memcpy(&px,&x,4);memcpy(&py,&y,4);memcpy(&pz,&z,4);memcpy(&rad,&radius,4);
    uint32_t h=px^(py*7u)^(pz*191u)^(rad*223u);
    h^=(uint32_t)nm|((uint32_t)nc<<8)|((uint32_t)no<<16);
    if(nm)h^=must[0]*0x9e3779b1u;
    if(nc)h^=cant[0]*0xd168aaadu;
    if(no)h^=oneof[0]*0xaf723597u;
    return (h^(h>>16))*2654435761u;
}
static inline int fl_prefer_engine(uint32_t key) {
    FlOrderChoice *c=&fl_order_choices[key>>28];
    if(!c->uses || key!=c->key)return 0;
    --c->uses;
    return 1;
}
static inline void fl_note_ambiguity(uint32_t key) {
    fl_order_choices[key>>28]=(FlOrderChoice){key,15};
}
