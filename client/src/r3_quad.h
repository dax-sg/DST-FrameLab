/* Optional RAM representation of immutable XYUV streams. Do not infer
 * topology from a file name, float tolerance, vertex count or draw mode.
 * Only remove byte-identical duplicates ABCBDC -> ABCD. All lookups use
 * the original byte length, including a later rebind as an index buffer. */
#pragma once
#include <stdint.h>
#include <string.h>

static inline int fl_quad_exact(const unsigned char *src,size_t n) {
    if(!src || !n || n%96)return 0;
    for(size_t off=0;off<n;off+=96){
        const unsigned char *p=src+off;
        if(memcmp(p+16,p+48,16) || memcmp(p+32,p+80,16))return 0;
    }
    return 1;
}

static inline void fl_quad_pack(unsigned char *dst,const unsigned char *src,size_t n) {
    for(size_t i=0;i<n;i+=96,dst+=64){
        memcpy(dst,src+i,48);
        memcpy(dst+48,src+i+64,16);
    }
}

static inline size_t fl_quad_at(size_t vertex) {
    static const unsigned char order[6]={0,1,2,1,3,2};
    return (vertex/6u)*64u+16u*order[vertex%6u];
}

/* Callers check the complete logical range first. Never read padding. */
static inline void fl_quad_range(unsigned char *to,const unsigned char *src,size_t start,size_t size){
    while(size){
        size_t skip=start%16u,take=16u-skip;
        if(take>size)take=size;
        memcpy(to,src+fl_quad_at(start/16u)+skip,take);
        to+=take;start+=take;size-=take;
    }
}
