/* =========================================================================
** Opt 7 & 8: Zero-Copy SpatialHash Circle Queries + SimProxy::FindEntities
** ========================================================================= */

SJ_SRV_API const SjMsvcSpatialCell *sj_srv_spatial_find_cell(
    const SjMsvcSpatialCell *begin,
    const SjMsvcSpatialCell *end,
    int32_t cx, int32_t cz)
{
  size_t lo = 0;
  size_t hi = (end > begin) ? (size_t)(end - begin) : 0;

  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    const SjMsvcSpatialCell *c = &begin[mid];
    if (c->cx < cx || (c->cx == cx && c->cz < cz))
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo < (size_t)(end - begin)) {
    const SjMsvcSpatialCell *c = &begin[lo];
    if (c->cx == cx && c->cz == cz)
      return c;
  }
  return NULL;
}

/* For at most 32 tag IDs, test the entire vector in up to eight loads.
 * The end loads can overlap the front loads, but stay inside [0,count).
 * Membership depends on exact uint32 equality, not a Bloom filter. */
static inline __m128i fl_matching_tags4(const uint32_t *tags, __m128i needle)
{
  return _mm_cmpeq_epi32(needle, _mm_loadu_si128((const __m128i *)tags));
}

static inline int fl_has_short_tag(const uint32_t *tags, uint32_t count, uint32_t hash)
{
  if (count < 4u) {
    for (uint32_t i = 0; i < count; ++i)
      if (tags[i] == hash) return 1;
    return 0;
  }
  __m128i h = _mm_set1_epi32((int)hash);
  __m128i any = fl_matching_tags4(tags, h);
  if (_mm_movemask_epi8(any)) return 1;
  if (count > 4u) {
    const uint32_t *end = tags + count;
    any = _mm_or_si128(any, fl_matching_tags4(end - 4, h));
    if (count > 8u) {
      any = _mm_or_si128(any, fl_matching_tags4(tags + 4, h));
      any = _mm_or_si128(any, fl_matching_tags4(end - 8, h));
      if (count > 16u) {
        any = _mm_or_si128(any, fl_matching_tags4(tags + 8, h));
        if (count > 20u) any = _mm_or_si128(any, fl_matching_tags4(end - 12, h));
        if (count > 24u) any = _mm_or_si128(any, fl_matching_tags4(tags + 12, h));
        if (count > 28u) any = _mm_or_si128(any, fl_matching_tags4(end - 16, h));
      }
    }
  }
  return _mm_movemask_epi8(any) != 0;
}

SJ_SRV_API int sj_srv_tagset_has_tag(const uint32_t *tags, uint32_t count,
                                     uint32_t hash)
{
  if (fl_tag_index && count <= 32u)
    return fl_has_short_tag(tags, count, hash);
  uint32_t lo = 0, hi = count;
  while (lo < hi) {
    uint32_t mid = lo + ((hi - lo) >> 1);
    if (tags[mid] < hash)
      lo = mid + 1;
    else
      hi = mid;
  }
  return (lo < count && tags[lo] == hash) ? 1 : 0;
}

/* Opt 8 v4: Single-pass SSE2 register-resident tag matcher for FindEntities.
   Loads each 4-tag chunk of etags ONCE and compares against all pre-splatted
   must/cant/oneof tags in XMM registers. */
#if FL_ROLE_CLIENT
SJ_SRV_API int sj_srv_find_ent_match_tags_sse2(const uint32_t *etags, uint32_t ecnt,
#else
static int fl_match_general(const uint32_t *etags, uint32_t ecnt,
#endif /* FL_ROLE_CLIENT */
                                               const uint32_t *must, uint32_t n_must,
                                               const uint32_t *cant, uint32_t n_cant,
                                               const uint32_t *oneof, uint32_t n_oneof)
{
  uint32_t i, j;
  uint32_t must_mask, oneof_hit;

  if (n_oneof > 0u && ecnt == 0u)
    return 0;
  /* Repeated requirements can refer to the same entity tag. */
  if (n_must != 0u && ecnt == 0u)
    return 0;
  if (n_must == 0u && n_cant == 0u && n_oneof == 0u)
    return 1;
  if (ecnt == 0u)
    return 1;

#if FL_ROLE_CLIENT
  /* Common single required/prohibited tags, including the implicit
   * classified exclusion. Preserve the full matcher for other shapes. */
  if (fl_tag_index && ecnt <= 32u && !n_oneof && n_must <= 1u && n_cant <= 1u)
    return (!n_must || fl_has_short_tag(etags, ecnt, *must)) &&
           (!n_cant || !fl_has_short_tag(etags, ecnt, *cant));
#else
  /* In common short filters a required miss, a forbidden hit or the
   * first true alternative can terminate early. Each term is exact,
   * even for repeated tags or collisions in a group mask. */
  if (fl_tag_index && ecnt<=32u && n_must<=2u && n_cant<=2u && n_oneof<=2u) {
    if ((n_must && !fl_has_short_tag(etags,ecnt,must[0])) ||
        (n_must==2u && !fl_has_short_tag(etags,ecnt,must[1])))return 0;
    if ((n_cant && fl_has_short_tag(etags,ecnt,cant[0])) ||
        (n_cant==2u && fl_has_short_tag(etags,ecnt,cant[1])))return 0;
    return !n_oneof || fl_has_short_tag(etags,ecnt,oneof[0]) ||
           (n_oneof==2u && fl_has_short_tag(etags,ecnt,oneof[1]));
  }
#endif /* FL_ROLE_CLIENT */
  if (n_must <= 4u && n_cant <= 8u && n_oneof <= 4u) {
    __m128i vm[4], vc[8], vo[4];
    uint32_t want_must = (n_must > 0u) ? ((1u << n_must) - 1u) : 0u;
    must_mask = 0u;
    oneof_hit = (n_oneof == 0u) ? 1u : 0u;

    for (j = 0; j < n_must; j++)  vm[j] = _mm_set1_epi32((int)must[j]);
    for (j = 0; j < n_cant; j++)  vc[j] = _mm_set1_epi32((int)cant[j]);
    for (j = 0; j < n_oneof; j++) vo[j] = _mm_set1_epi32((int)oneof[j]);

    i = 0u;
    for (; i + 4u <= ecnt; i += 4u) {
      __m128i v = _mm_loadu_si128((const __m128i *)(const void *)(etags + i));
      if (n_cant > 0u) {
        __m128i acc = _mm_cmpeq_epi32(v, vc[0]);
        for (j = 1u; j < n_cant; j++)
          acc = _mm_or_si128(acc, _mm_cmpeq_epi32(v, vc[j]));
        if (_mm_movemask_epi8(acc) != 0)
          return 0;
      }
      if (must_mask != want_must) {
        for (j = 0; j < n_must; j++) {
          if ((must_mask & (1u << j)) == 0u &&
              _mm_movemask_epi8(_mm_cmpeq_epi32(v, vm[j])) != 0)
            must_mask |= (1u << j);
        }
      }
      if (!oneof_hit) {
        __m128i acc = _mm_cmpeq_epi32(v, vo[0]);
        for (j = 1u; j < n_oneof; j++)
          acc = _mm_or_si128(acc, _mm_cmpeq_epi32(v, vo[j]));
        if (_mm_movemask_epi8(acc) != 0)
          oneof_hit = 1u;
      }
    }
    for (; i < ecnt; i++) {
      uint32_t t = etags[i];
      for (j = 0; j < n_cant; j++) {
        if (t == cant[j])
          return 0;
      }
      if (must_mask != want_must) {
        for (j = 0; j < n_must; j++) {
          if (t == must[j])
            must_mask |= (1u << j);
        }
      }
      if (!oneof_hit) {
        for (j = 0; j < n_oneof; j++) {
          if (t == oneof[j]) {
            oneof_hit = 1u;
            break;
          }
        }
      }
    }
    return (must_mask == want_must && oneof_hit != 0u) ? 1 : 0;
  }

  for (j = 0; j < n_cant; j++) {
    if (sj_srv_tagset_has_tag(etags, ecnt, cant[j]))
      return 0;
  }
  for (j = 0; j < n_must; j++) {
    if (!sj_srv_tagset_has_tag(etags, ecnt, must[j]))
      return 0;
  }
  if (n_oneof > 0u) {
    for (j = 0; j < n_oneof; j++) {
      if (sj_srv_tagset_has_tag(etags, ecnt, oneof[j]))
        return 1;
    }
    return 0;
  }
  return 1;
}

#if !FL_ROLE_CLIENT
/* Two positive terms and at most one exclusion. Every positive hit is
 * confirmed against the live list, even when both bloom bits collided.
 * The last vector may overlap a prior one but never reads past the end. */
static inline __attribute__((always_inline)) int fl_exact_pair(
    const uint32_t *tags,uint32_t n,const uint32_t *pair,int both) {
    if(n<4u) {
        int x=0,y=0;
        for(unsigned i=0;i<n;i++){
            x|=tags[i]==pair[0];
            y|=tags[i]==pair[1];
        }
        return both?(x&y):(x|y);
    }
    __m128i a=_mm_set1_epi32((int)pair[0]), b=_mm_set1_epi32((int)pair[1]);
    __m128i x=_mm_setzero_si128(),y=x;
    unsigned i=0;
    for(;;) {
        const __m128i v=_mm_loadu_si128((const __m128i*)(tags+i));
        x=_mm_or_si128(x,_mm_cmpeq_epi32(v,a));
        y=_mm_or_si128(y,_mm_cmpeq_epi32(v,b));
        if(both ? (_mm_movemask_epi8(x) && _mm_movemask_epi8(y))
                : _mm_movemask_epi8(_mm_or_si128(x,y)))return 1;
        if(i+4>=n)return 0;
        i=i+8>n?n-4:i+4;
    }
}
/* The plain query and one required tag (plus optional INLIMBO) are very
 * common. Avoid preparing the general filter's stack on this path. */
SJ_SRV_API inline __attribute__((always_inline)) int sj_srv_find_ent_match_tags_sse2(
    const uint32_t *etags,uint32_t ecnt,const uint32_t *must,uint32_t n_must,
    const uint32_t *cant,uint32_t n_cant,const uint32_t *oneof,uint32_t n_oneof) {
  if (!n_oneof && (n_must|n_cant)<=1u && fl_tag_index && ecnt<=32u)
    return (!n_must || fl_has_short_tag(etags,ecnt,*must)) &&
           (!n_cant || !fl_has_short_tag(etags,ecnt,*cant));
  if (fl_tag_index && ecnt<=32 && n_cant<=1u) {
    if(n_oneof==2u && n_must<=1u)
       return (!n_must || fl_has_short_tag(etags,ecnt,*must)) &&
       fl_exact_pair(etags,ecnt,oneof,0) &&
       (!n_cant || !fl_has_short_tag(etags,ecnt,*cant));
    if(n_must==2u && !n_oneof)return fl_exact_pair(etags,ecnt,must,1) &&
       (!n_cant || !fl_has_short_tag(etags,ecnt,*cant));
  }
  return fl_match_general(etags,ecnt,must,n_must,cant,n_cant,oneof,n_oneof);
}

/* Native visitor only. Keep eligibility checks for this filter out of the
 * regular snapshot and group paths. The generic matcher remains authoritative
 * for all other input shapes. */
static inline __attribute__((always_inline)) int fl_native_match_tags(
    const uint32_t *etags,uint32_t ecnt,const uint32_t *must,uint32_t n_must,
    const uint32_t *cant,uint32_t n_cant,const uint32_t *oneof,uint32_t n_oneof) {
  /* A single required tag and two exclusions (often the automatic
   * INLIMBO plus one caller tag). Test the live one/two-word list
   * once, without touching spare capacity or assuming sorted input. */
  if (ecnt<=2u && !n_oneof && n_must==1u && n_cant==2u && fl_tag_index) {
    if (!ecnt)return 0;
    const uint32_t a=etags[0],b=ecnt==2u?etags[1]:a;
    return ((a==must[0]) | (b==must[0])) &
           ((a!=cant[0]) & (b!=cant[0]) & (a!=cant[1]) & (b!=cant[1]));
  }
  return sj_srv_find_ent_match_tags_sse2(etags,ecnt,must,n_must,cant,n_cant,oneof,n_oneof);
}

#endif /* FL_ROLE_CLIENT */
typedef uint8_t (*srv_cell_circle_fn)(void *sh, const float *center2,
                                      float radius, float min_x,
                                      float min_z, float max_x, float max_z);
typedef uint8_t (*srv_spatial_vis_fn)(void *ctx, void *ent);
typedef void    (*srv_vec_insert_n_fn)(SjMsvcPtrVec *vec, void **pos,
                                       size_t count, void *const *val);

FL_GLOBAL srv_cell_circle_fn  g_srv_cell_circle_fn FL_INIT(NULL);
FL_GLOBAL srv_spatial_vis_fn  g_srv_spatial_vis_cached FL_INIT(NULL);
FL_GLOBAL srv_spatial_vis_fn  g_srv_spatial_vis_raw FL_INIT(NULL);
FL_GLOBAL srv_vec_insert_n_fn g_srv_vec_insert_n FL_INIT(NULL);

/* Opt 7 v2 (R29B Opt 72B-1): 64-slot direct-mapped (cx, cz) cell hash cache over
   sorted 40-byte SjMsvcSpatialCell array. Self-verifies (sh, beg, end, cell->cx/cz). */
FL_GLOBAL SjSrvShCellHt64 g_srv_sh_cell_ht64;

SJ_SRV_API const SjMsvcSpatialCell *sj_srv_sh_cell_ht64_find(SjSrvShCellHt64 *ht,
                                                             const void *sh,
                                                             const SjMsvcSpatialCell *beg,
                                                             const SjMsvcSpatialCell *end,
                                                             int32_t cx, int32_t cz)
{
  size_t n = (end > beg) ? (size_t)(end - beg) : 0u;
  const SjMsvcSpatialCell *c;
  uint32_t h;
  if (n == 0u)
    return NULL;
  h = (((uint32_t)cx * 2654435761u) ^ ((uint32_t)cz * 2246822519u));
  h = (h ^ (h >> 16)) & (SJ_SRV_SH_CELL_HT64_SIZE - 1u);
  if (ht) {
    const SjSrvShCellHt64Slot *sl = &ht->slots[h];
    if (sl->sh == sh && sl->beg == beg && sl->end == end &&
        sl->cx == cx && sl->cz == cz && sl->cell != NULL) {
      if (sl->cell >= beg && sl->cell < end &&
          sl->cell->cx == cx && sl->cell->cz == cz)
        return sl->cell;
    }
  }
  c = sj_srv_spatial_find_cell(beg, end, cx, cz);
  if (c && ht) {
    SjSrvShCellHt64Slot *sl = &ht->slots[h];
    sl->sh   = sh;
    sl->beg  = beg;
    sl->end  = end;
    sl->cell = c;
    sl->cx   = cx;
    sl->cz   = cz;
  }
  return c;
}

#if !defined(FL_V8_LINK) && !LJ_HASGCARENA
#include "order.c"
#endif
