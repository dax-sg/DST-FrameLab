#include "../src/r3_quad.h"
#include <stdlib.h>
/* Bench-only bridge for verify_quads.py, never linked with either mod. */
__declspec(dllexport) int verify_quads(const unsigned char *raw, size_t n) {
    if(!fl_quad_exact(raw,n))return 0;
    unsigned char *small=malloc(n/96*64),*copy=malloc(n);
    if(!small||!copy){free(copy);free(small);return -1;}
    fl_quad_pack(small,raw,n);
    fl_quad_range(copy,small,0,n);
    int same=memcmp(copy,raw,n)==0;
    free(copy);free(small);
    return same?1:-1;
}
