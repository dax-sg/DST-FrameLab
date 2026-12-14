/* Exactly two four-lane groups in the original x/y/z iteration order.
 * Preserve division, addition order, clipping and non-finite fallbacks. */
static inline __m128 fl_project_row(const float *r,__m128 x,__m128 y,__m128 z){
    __m128 v=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(r[0]),x),_mm_set1_ps(r[3]));
    v=_mm_add_ps(v,_mm_mul_ps(_mm_set1_ps(r[1]),y));
    return _mm_add_ps(v,_mm_mul_ps(_mm_set1_ps(r[2]),z));
}
static inline int fl_finite4(__m128 x) {
    const __m128i exp=_mm_set1_epi32(0x7f800000);
    __m128i v=_mm_and_si128(_mm_castps_si128(x),exp);
    return !_mm_movemask_epi8(_mm_cmpeq_epi32(v,exp));
}
/* SSE min/max return the second operand on ties. Earlier corners win. */
static inline __m128 fl_rect4(__m128 x,__m128 y){
    __m128 first=_mm_shuffle_ps(x,y,_MM_SHUFFLE(2,0,2,0));
    __m128 second=_mm_shuffle_ps(x,y,_MM_SHUFFLE(3,1,3,1));
    __m128 base=_mm_min_ps(second,first), top=_mm_max_ps(second,first);
    first=_mm_shuffle_ps(base,top,_MM_SHUFFLE(2,0,2,0));
    second=_mm_shuffle_ps(base,top,_MM_SHUFFLE(3,1,3,1));
    __m128 lo=_mm_min_ps(second,first),hi=_mm_max_ps(second,first);
    return _mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,2,1,0));
}
static inline int fl_project8(const float *pv,float x0,float y0,float z0,float x1,float y1,float z1,SjBloomRect *out){
    __m128 y=_mm_set_ps(y1,y1,y0,y0),z=_mm_set_ps(z1,z0,z1,z0),batch[2];
    for (int i=0;i<2;++i) {
        __m128 x=_mm_set1_ps(i?x1:x0);
        __m128 w=fl_project_row(pv+12,x,y,z);
        if(!fl_finite4(w) || _mm_movemask_ps(_mm_cmpgt_ps(w,_mm_set1_ps(.1f)))!=15)return 0;
        __m128 inv=_mm_div_ps(_mm_set1_ps(1.f),w);
        __m128 nx=_mm_mul_ps(fl_project_row(pv,x,y,z),inv);
        __m128 ny=_mm_mul_ps(fl_project_row(pv+4,x,y,z),inv);
        if(!fl_finite4(nx)||!fl_finite4(ny))return 0;
        batch[i]=fl_rect4(nx,ny);
    }
    __m128 a=_mm_min_ps(batch[1],batch[0]),b=_mm_max_ps(batch[1],batch[0]);
    _Static_assert(sizeof(SjBloomRect)==sizeof(__m128),"rect layout");
    __m128 r=_mm_shuffle_ps(a,b,_MM_SHUFFLE(3,2,1,0));
    memcpy(out,&r,sizeof(r));
    return 1;
}
