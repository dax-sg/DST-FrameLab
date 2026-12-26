/* Build 768513 uses a different order for ties from the stable radix sort.
 * Compare nonnegative float representations. If a pair is not clearly
 * separated, delegate the query to the engine. No distance, position, tag or
 * time step is changed. A few ULPs also cover alternate evaluation orders. */
FL_GLOBAL uint64_t fl_order_native;
static inline int fl_needs_game_order(const SjSrvFindEntItem *items,size_t n) {
    if(n<2)return 0;
    uint32_t prev;
    memcpy(&prev,&items[0].dist2,4);
    if(prev>=0x7f800000u)return 1;
    size_t i=1;
    /* Every valid nonnegative finite bit pattern and its +8 tolerance
     * fit in int32. The first invalid key fails against a valid predecessor.
     * Only load complete pairs of items; scalar tail includes short lists. */
    _Static_assert(sizeof(SjSrvFindEntItem)==8 && offsetof(SjSrvFindEntItem,dist2)==0,"rank layout");
    __m128i before=_mm_cvtsi32_si128((int)prev);
    for(;i+4<=n;i+=4) {
        __m128 a=_mm_castsi128_ps(_mm_loadu_si128((const __m128i *)(items+i)));
        __m128 b=_mm_castsi128_ps(_mm_loadu_si128((const __m128i *)(items+i+2)));
        __m128i d=_mm_castps_si128(_mm_shuffle_ps(a,b,_MM_SHUFFLE(2,0,2,0)));
        __m128i prior=_mm_or_si128(_mm_slli_si128(d,4),before);
        __m128i apart=_mm_cmpgt_epi32(d,_mm_add_epi32(prior,_mm_set1_epi32(8)));
        __m128i finite=_mm_cmpgt_epi32(_mm_set1_epi32(0x7f800000),d);
        if(_mm_movemask_epi8(_mm_and_si128(apart,finite))!=0xffff)return 1;
        before=_mm_srli_si128(d,12);
    }
    prev=(uint32_t)_mm_cvtsi128_si32(before);
    for(;i<n;i++) {
        uint32_t next;
        memcpy(&next,&items[i].dist2,4);
        if(next>=0x7f800000u || next<=prev+8u)return 1;
        prev=next;
    }
    return 0;
}

/* Share only a short-lived choice of algorithm between nearby requests.
 * If several similar queries found ambiguous distances, try ordering fresh
 * results in the game first. This hint never authorizes order replay.
 * A collision here can only select the existing native search. Unlike a
 * tag summary, this hint is not consulted to exclude a single entity. */
static uint64_t fl_order_hints;
static inline void fl_forget_orders(void) {
    fl_space.repeat.ready=0;
    memset(fl_space.choices,0,sizeof(fl_space.choices));
}
static inline uint32_t fl_query_shape(float x,float y,float z,float radius,
    const uint32_t *must,int nm,const uint32_t *cant,int nc,const uint32_t *oneof,int no) {
    uint32_t px,py,pz,rad;
    /* Finite coordinates in [-1e6,1e6] have already been validated. */
    px=(uint32_t)(int32_t)floorf(x*(1.f/16.f));
    pz=(uint32_t)(int32_t)floorf(z*(1.f/16.f));
    memcpy(&py,&y,4); memcpy(&rad,&radius,4);
    uint32_t h=px*0x85ebca6bu^(py*7u)^(pz*0xc2b2ae35u)^(rad*223u);
    h^=(uint32_t)nm|((uint32_t)nc<<8)|((uint32_t)no<<16);
    for(int j=0;j<nm;j++)h=(h^must[j])*0x9e3779b1u;
    for(int j=0;j<nc;j++)h=(h^cant[j])*0xd168aaadu;
    for(int j=0;j<no;j++)h=(h^oneof[j])*0xaf723597u;
    return (h^(h>>16))*2654435761u;
}
/* Bound the optional temporary allocation to 16 KiB on x64. This is
 * only the initial capacity. Growth and result membership are unchanged. */
static inline uint16_t fl_order_capacity(size_t n) {
    if(n<20u)return 20u;
    if(n>=1821u)return 2048u;
    return (uint16_t)(n+n/8u);
}
static inline int fl_prefer_engine(uint32_t key,size_t *reserve) {
    FlOrderChoice *c=&fl_space.choices[key>>23];
    if(!c->uses || key!=c->key)return 0;
    --c->uses;
    ++fl_order_hints;
    *reserve=c->reserve;
    return 1;
}
static inline void fl_note_ambiguity(uint32_t key,size_t n) {
    FlOrderChoice *c=&fl_space.choices[key>>23];
    unsigned seen=(c->key==key)?c->repeats:0u;
    if(seen<4u) ++seen;
    /* One extra preference for the second *live* observation. After a
     * dense tie, use an odd budget (1/3/7/15). Rechecking a full pair
     * then starts at its first query, not between the two observations.
     * This changes routing only, never eligibility to reuse an order. */
    const unsigned paired=n>=FL_REPLAY_MIN && n<=FL_REPLAY_MAX;
    *c=(FlOrderChoice){key,(uint8_t)seen,(uint8_t)((1u<<seen)-2u+paired),fl_order_capacity(n)};
}
static inline void fl_note_clear_order(uint32_t key) {
    FlOrderChoice *c=&fl_space.choices[key>>23];
    if(c->key==key)c->repeats=0;
}
