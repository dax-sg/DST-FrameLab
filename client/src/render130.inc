/* Acceleration for the Win64 graphic client. No additional game entry points.
 * Uniform top pointers and GL state are never cached here. Each lookup starts
 * from the live table. A hash collision falls through to the original search. */
typedef struct FlSlotHint {
    uint64_t key;
    size_t offset;
} FlSlotHint;
typedef struct FlRenderHints {
    FlSlotHint hint[1024];
    const void *stacks,*buckets;
    uint32_t bucket_count;
    uint32_t epoch;
} FlRenderHints;
static FlRenderHints fl_render_hints;
static uint32_t fl_render_epoch;
static inline void fl_render_boundary(void) {
    uint32_t epoch=__atomic_load_n(&fl_render_epoch,__ATOMIC_ACQUIRE);
    if(fl_render_hints.epoch!=epoch) {
        /* Only the render thread resets its own data after a VM transition. */
        memset(&g_uc_val_cache,0,sizeof(g_uc_val_cache));
        memset(&g_uc_slot_cache,0,sizeof(g_uc_slot_cache));
        memset(&fl_render_hints,0,sizeof(fl_render_hints));
        fl_render_hints.epoch=epoch;
    }
}
static inline void fl_validate_hints(FlRenderHints *r,SjUniformSlotCache *sc,const void *table,
                                     const void *stacks,const void *buckets,uint32_t bucket_count,
                                     uint32_t n) {
    if (r->stacks!=stacks || r->buckets!=buckets || r->bucket_count!=bucket_count) {
        sc->last_utable=NULL;
        r->stacks=stacks;
        r->buckets=buckets;
        r->bucket_count=bucket_count;
    }
    uint32_t old=sc->gen;
    sj_uc_slot_validate_table(sc,table,n);
    if(sc->gen<old)memset(r->hint,0,sizeof(r->hint));
}
static inline FlSlotHint *fl_hint_for(FlRenderHints *r,uint32_t hash) {
    return &r->hint[(hash*0x9e3779b9U)>>22];
}
static inline uint64_t fl_hint_key(uint32_t gen,uint32_t hash) {
    return ((uint64_t)gen<<32)|hash;
}
/* Exact comparison, including signed zero and distinct NaN payloads. */
static inline int fl_same_or_store_matrix(uint8_t *old,const void *data) {
    __m128i *o=(__m128i *)(void *)old;
    const __m128i *d=(const __m128i *)data;
    const __m128i a=_mm_loadu_si128(d), b=_mm_loadu_si128(d+1);
    const __m128i c=_mm_loadu_si128(d+2), e=_mm_loadu_si128(d+3);
    const __m128i x=_mm_xor_si128(a,_mm_loadu_si128(o));
    const __m128i y=_mm_xor_si128(b,_mm_loadu_si128(o+1));
    const __m128i z=_mm_xor_si128(c,_mm_loadu_si128(o+2));
    const __m128i w=_mm_xor_si128(e,_mm_loadu_si128(o+3));
    const __m128i diff=_mm_or_si128(_mm_or_si128(x,y),_mm_or_si128(z,w));
    if(_mm_movemask_epi8(_mm_cmpeq_epi8(diff,_mm_setzero_si128()))==65535)return 1;
    _mm_storeu_si128(o,a); _mm_storeu_si128(o+1,b);
    _mm_storeu_si128(o+2,c); _mm_storeu_si128(o+3,e);
    return 0;
}
