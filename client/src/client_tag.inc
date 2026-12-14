/* Share the existing immutable-string bytes with the HasTag argument check.
 * A hash or a GC object address alone cannot prove equality. A caller taking
 * the general hash path may insert strings with embedded NUL bytes. */
_Static_assert(sizeof(SjSrvGcStrHashSlot)==64,"keep the existing hash cache size");
static inline int fl_equal_tag_text(const char *a,const char *b,uint32_t n) {
    if(n<4u)return !n || memcmp(a,b,n)==0;
    if(n<=8u) {
        uint32_t x,y,z,w;
        memcpy(&x,a,4);memcpy(&y,b,4);
        memcpy(&z,a+n-4,4);memcpy(&w,b+n-4,4);
        return ((x^y)|(z^w))==0;
    }
    if(n<=16u) {
        uint64_t x,y,z,w;
        memcpy(&x,a,8);memcpy(&y,b,8);
        memcpy(&z,a+n-8,8);memcpy(&w,b+n-8,8);
        return ((x^y)|(z^w))==0;
    }
    if(n<=32u) {
        __m128i x=_mm_loadu_si128((const __m128i *)(const void *)a);
        __m128i y=_mm_loadu_si128((const __m128i *)(const void *)b);
        __m128i z=_mm_loadu_si128((const __m128i *)(const void *)(a+n-16));
        __m128i w=_mm_loadu_si128((const __m128i *)(const void *)(b+n-16));
        return _mm_movemask_epi8(_mm_and_si128(_mm_cmpeq_epi8(x,y),_mm_cmpeq_epi8(z,w)))==65535;
    }
    return memcmp(a,b,n)==0;
}
static inline int fl_checked_tag_hash(uint32_t hash,const char *s,uint32_t n,uint32_t *out) {
    SjSrvGcStrHashSlot *sl=&g_srv_gcstr_hcache[hash&SJ_SRV_GCSTR_HCACHE_MASK];
    if(n<=SJ_SRV_GCSTR_HCACHE_MAXL && sl->plain && sl->lj_hash==hash &&
       sl->len==n && fl_equal_tag_text(sl->bytes,s,n)){
        *out=sl->klei_hash;
        return 1;
    }
    if(memchr(s,0,n))return 0;
    *out=sj_srv_gcstr_klei_hash_raw(hash,s,n,NULL);
    if(n<=SJ_SRV_GCSTR_HCACHE_MAXL)sl->plain=1;
    return 1;
}
