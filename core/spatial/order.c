/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#include "order.h"
#include <emmintrin.h>
#include <stdlib.h>
#include <string.h>
/* Stable nonnegative distance order. Use insertion sort for tiny lists,
 * three exact 9-bit digits for eligible large lists and the original
 * four-byte scheme otherwise. Preserve the original IEEE-754 payload. */
static void sj_srv_find_ent_insertion_sort(SjSrvFindEntItem *a, size_t n)
{
  size_t i;
  for (i = 1u; i < n; i++) {
    SjSrvFindEntItem v = a[i];
    size_t j = i;
    while (j > 0u && a[j - 1u].dist2 > v.dist2) {
      a[j] = a[j - 1u];
      j--;
    }
    a[j] = v;
  }
}

static inline void fl_radix_prefix(uint32_t *c,unsigned bins) {
    __m128i carry=_mm_setzero_si128();
    for (unsigned b=0;b<bins;b+=4) {
      __m128i x=_mm_load_si128((const __m128i *)(c+b));
      x=_mm_add_epi32(x,_mm_slli_si128(x,4));
      x=_mm_add_epi32(x,_mm_slli_si128(x,8));
      _mm_store_si128((__m128i *)(c+b),_mm_add_epi32(carry,_mm_slli_si128(x,4)));
      carry=_mm_add_epi32(carry,_mm_shuffle_epi32(x,0xff));
    }
}

/* For a large result with closely ranged float encodings, subtraction
 * of a common unsigned offset leaves 27 significant key bits. Test the
 * full range before changing either array. This is an exact translation
 * of the keys, never a quantization of the distances. */
static __attribute__((noinline)) int fl_radix27(SjSrvFindEntItem *a,SjSrvFindEntItem *tmp,size_t n) {
  uint32_t lo=UINT32_MAX,hi=0;
  for(size_t i=0;i<n;i++) {
    uint32_t x;
    memcpy(&x,&a[i].dist2,sizeof(x));
    if(x<lo)lo=x;
    if(x>hi)hi=x;
  }
  if(hi>=0x7f800000u || hi-lo>=0x8000000u)return 0;
  if(hi==lo)return 1;
  _Alignas(16) uint32_t hist[3][512]={0};
  for(size_t i=0;i<n;i++) {
    uint32_t x;
    memcpy(&x,&a[i].dist2,sizeof(x));
    x-=lo;
    ++hist[0][x&511u];
    ++hist[1][(x>>9)&511u];
    ++hist[2][x>>18];
  }
  SjSrvFindEntItem *from=a,*to=tmp;
  for(unsigned pass=0;pass<3;pass++) {
    uint32_t *row=hist[pass];
    if(row[0]==n)continue;
    fl_radix_prefix(row,512);
    for(size_t i=0;i<n;i++) {
      uint32_t x;
      memcpy(&x,&from[i].dist2,sizeof(x));
      to[row[((x-lo)>>(pass*9))&511u]++]=from[i];
    }
    SjSrvFindEntItem *other=from;
    from=to;to=other;
  }
  if(from!=a)memcpy(a,from,n*sizeof(*a));
  return 1;
}

void sj_srv_find_ent_radix_sort(SjSrvFindEntItem *items, size_t n)
{
  _Alignas(16) uint32_t cnt[4][256];
  /* Sorting is a leaf operation: no Lua or host callbacks while borrowed.
     Keep this separate from query results, which survive Lua allocation. */
  static _Thread_local _Alignas(64) SjSrvFindEntItem radix_tmp[4096];
  SjSrvFindEntItem *tmp = radix_tmp;
  SjSrvFindEntItem *src = items;
  SjSrvFindEntItem *dst;
  int heap_tmp = 0;
  size_t i;
  int p;

  if (!items || n <= 1u)
    return;
  if (n <= 24u) {
    sj_srv_find_ent_insertion_sort(items, n);
    return;
  }
  if (n > sizeof(radix_tmp) / sizeof(radix_tmp[0])) {
    tmp = (SjSrvFindEntItem *)malloc(n * sizeof(SjSrvFindEntItem));
    if (!tmp) {
      sj_srv_find_ent_insertion_sort(items, n);
      return;
    }
    heap_tmp = 1;
  }

  if(n>=384u && fl_radix27(items,tmp,n)) {
    if(heap_tmp)free(tmp);
    return;
  }
  memset(cnt, 0, sizeof(cnt));
  for (i = 0u; i < n; i++) {
    uint32_t k;
    memcpy(&k, &items[i].dist2, sizeof(k));
    if (k == 0x80000000u) k = 0u; /* normalize -0.0f -> +0.0f */
    cnt[0][k & 0xffu]++;
    cnt[1][(k >> 8) & 0xffu]++;
    cnt[2][(k >> 16) & 0xffu]++;
    cnt[3][(k >> 24) & 0xffu]++;
  }

  uint32_t first;
  memcpy(&first,&items[0].dist2,sizeof(first));
  if(first==0x80000000u)first=0u;
  dst = tmp;
  for (p = 0; p < 4; p++) {
    uint32_t *c = cnt[p];
    unsigned shift=(unsigned)p*8u;
    /* A constant byte must be the first item's byte. Prefix counts
     * describe stable output offsets, with four counters per SSE2 word. */
    if (c[(first>>shift)&255u]==(uint32_t)n)continue;
    fl_radix_prefix(c,256);
    {
      /* Little-endian Win64. Only the most significant byte of a
       * negative zero needs normalization. Scatter the original item. */
      if(p<3) {
        for(i=0;i<n;i++) {
          unsigned k=((const uint8_t *)&src[i].dist2)[p];
          dst[c[k]++]=src[i];
        }
      } else {
        for(i=0;i<n;i++) {
          uint32_t k;
          memcpy(&k,&src[i].dist2,sizeof(k));
          dst[c[k==0x80000000u?0u:(k>>24)]++]=src[i];
        }
      }
      {
        SjSrvFindEntItem *sw = src;
        src = dst;
        dst = sw;
      }
    }
  }

  if (src != items)
    memcpy(items, src, n * sizeof(SjSrvFindEntItem));
  if (heap_tmp)
    free(tmp);
}

