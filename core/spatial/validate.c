#include "validate.h"
#include <math.h>
#include <emmintrin.h>
#include <string.h>

/* Server and client share the policy, not the state. Only the active
   spatial owner may call this code. No old entity pointer is dereferenced.
   The entire enclosing grid rectangle is verified, including NON-matches:
   a previously hidden or excluded entity can enter the next result.
   Work and storage are strictly bounded. No lookup trusts a fingerprint. */
static const SjMsvcSpatialCell *fl_first_cell(const SjMsvcSpatialCell *lo,
        const SjMsvcSpatialCell *hi,int x,int z) {
    while(lo<hi){
        const SjMsvcSpatialCell *p=lo+(hi-lo)/2;
        if(p->cx<x || (p->cx==x && p->cz<z))lo=p+1;
        else hi=p;
    }
    return lo;
}
static inline int fl_long_tags_equal(const uint32_t *a,const uint32_t *b,uint32_t n) {
    /* The caller handles 0..2. Lists of 3..6 words are compared in
       overlapping pairs. The source can end on an inaccessible page. */
    if(n<=6u){
        uint64_t v1,u1,v2,u2;
        memcpy(&v1,a,8);memcpy(&u1,b,8);
        memcpy(&v2,a+n-2,8);memcpy(&u2,b+n-2,8);
        if((v1^u1)|(v2^u2))return 0;
        if(n<=4u)return 1;
        memcpy(&v1,a+2,8);memcpy(&u1,b+2,8);
        return v1==u1;
    }
    /* 7..16 words: compare the first and last 16-byte ranges, then
       their inner neighbours only when needed. All loads are inside
       the active tag span, including for unaligned, page-final lists. */
    if(n<=16u) {
        __m128i lo, hi, refLo, refHi;
        memcpy(&lo,a,16);memcpy(&refLo,b,16);
        memcpy(&hi,a+n-4,16);memcpy(&refHi,b+n-4,16);
        __m128i bits=_mm_or_si128(_mm_xor_si128(lo,refLo),_mm_xor_si128(hi,refHi));
        if(n>8u) {
            memcpy(&lo,a+4,16);memcpy(&refLo,b+4,16);
            memcpy(&hi,a+n-8,16);memcpy(&refHi,b+n-8,16);
            bits=_mm_or_si128(bits,_mm_or_si128(_mm_xor_si128(lo,refLo),_mm_xor_si128(hi,refHi)));
        }
        return _mm_movemask_epi8(_mm_cmpeq_epi8(bits,_mm_setzero_si128()))==0xffff;
    }
    return !memcmp(a,b,n*sizeof(*a));
}
/* Check the fixed fields before chasing the tag pointer. Count and
   identity are observed from this exact live member on every call. */
static inline __attribute__((always_inline)) int fl_same_live(
        const FlRepeatItem *a,const uint8_t *e,const uint32_t *values) {
    if(!e)return 0;
    const SjMsvcTagSet *ts=(const SjMsvcTagSet*)(e+0x150);
    const uint32_t length=ts->count;
    uint64_t xy,expected;uint32_t id,z;
    memcpy(&xy,e+0x200,8);memcpy(&expected,a->xyz,8);
    memcpy(&z,e+0x208,4);memcpy(&id,e+8,4);
    const uint32_t delta=(a->hidden^e[0x20c])|(a->id^id)|
                         (a->xyz[2]^z)|(a->tags^length);
    if(((a->identity^(uintptr_t)e)|(xy^expected)|delta)!=0)return 0;
    if(!length)return 1;
    if(!ts->data)return 0;
    if(length==1)return a->small[0]==ts->data[0];
    if(length==2){
        uint64_t u,v;
        memcpy(&u,a->small,8);memcpy(&v,ts->data,8);
        return u==v;
    }
    return fl_long_tags_equal(values+a->small[0],ts->data,length);
}
static inline __attribute__((always_inline)) int fl_repeat_grid(FlRepeat *r,const FlRepeatKey *k,
        const SjMsvcSpatialCell *begin,const SjMsvcSpatialCell *end,int store) {
    if(!begin || !end || begin>=end || !(k->cell>=1.f && k->cell<=65536.f)
       || !(k->r>=0 && k->r<=k->cell*3.f) ||
       !(fabsf(k->x)<=1.e6f && fabsf(k->y)<=1.e6f && fabsf(k->z)<=1.e6f))return 0;
    const int x0=(int)floorf((k->x-k->r)/k->cell),x1=(int)floorf((k->x+k->r)/k->cell);
    const int z0=(int)floorf((k->z-k->r)/k->cell),z1=(int)floorf((k->z+k->r)/k->cell);
    unsigned cells=0,items=0,tags=0;
    for(int x=x0;x<=x1;++x) {
        const SjMsvcSpatialCell *p=fl_first_cell(begin,end,x,z0);
        for(;p<end && p->cx==x && p->cz<=z1;++p){
            if(p->ents.begin==p->ents.end)continue;
            if(!p->ents.begin || p->ents.end<p->ents.begin)return 0;
            size_t n=(size_t)(p->ents.end-p->ents.begin);
            if(n>FL_REPLAY_MAX-items || cells>=FL_REPLAY_CELLS)return 0;
            FlRepeatCell *region=&r->regions[cells++];
            if(store)*region=(FlRepeatCell){x,p->cz,(unsigned)n};
            else if(cells>r->cells || region->x!=x || region->z!=p->cz || region->size!=n)return 0;
            /* A hint for this cell only. Don't chase stale snapshot
               pointers. Dense arrays do better with hardware prefetch.
               The distance check uses modular unsigned address arithmetic
               in both directions and never decides whether a result is valid. */
            const int scattered=!store && n>=16u &&
                ((uintptr_t)p->ents.begin[7]-(uintptr_t)p->ents.begin[0]+16384u)>32768u;
            if(!store) {
                unsigned i=0;
                const FlRepeatItem *next=r->data+items;
                void* const* ent=p->ents.begin;
                if(scattered)for(;i+6u<n;++i){
                    const uintptr_t look=(uintptr_t)ent[i+6u];
                    if(look){
                        __builtin_prefetch((const void *)(look+0x180u),0,3);
                        __builtin_prefetch((const void *)(look+0x200u),0,3);
                    }
                    if(!fl_same_live(next+i,(const uint8_t*)ent[i],r->values))return 0;
                }
                for(;i<n;++i)
                    if(!fl_same_live(next+i,(const uint8_t*)ent[i],r->values))return 0;
                items+=(unsigned)n;
                continue;
            }
            for(unsigned i=0;i<n;++i){
                const uint8_t *e=(const uint8_t*)p->ents.begin[i];
                if(!e)return 0;
                const SjMsvcTagSet *ts=(const SjMsvcTagSet*)(e+0x150);
                uint32_t length=ts->count;
                if(length && !ts->data)return 0;
                FlRepeatItem *a=r->data+items++;
                a->identity=(uintptr_t)e;
                memcpy(&a->id,e+8,4);
                memcpy(a->xyz,e+0x200,12);
                a->hidden=e[0x20c];a->tags=length;
                if(length>FL_REPLAY_TAGS-tags)return 0;
                if(length<=2) {
                    if(length)a->small[0]=ts->data[0];
                    if(length==2)a->small[1]=ts->data[1];
                } else {
                    a->small[0]=tags;
                    memcpy(r->values+tags,ts->data,4u*length);
                }
                tags+=length;
            }
        }
        begin=p;
    }
    if(store){r->cells=cells;r->items=items;r->tags=tags;}
    /* All live member counts were compared to their bounded capture. */
    return cells==r->cells && items==r->items && items>=r->count;
}

int fl_grid_capture(FlRepeat *r,const FlRepeatKey *k,
                    const SjMsvcSpatialCell *begin,const SjMsvcSpatialCell *end) {
    return fl_repeat_grid(r,k,begin,end,1);
}
int fl_grid_validate(FlRepeat *r,const FlRepeatKey *k,
                     const SjMsvcSpatialCell *begin,const SjMsvcSpatialCell *end) {
    return fl_repeat_grid(r,k,begin,end,0);
}
