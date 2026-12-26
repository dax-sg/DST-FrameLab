/* Two adjacent ways share the original 64 slots. The pair's low
 * slot records only the last successful use (in existing padding).
 * A key match is just a candidate. Position epochs, tag validity and
 * the complete live vector are still verified by the caller. */
static inline unsigned fl_snap_choose(const FlSpatialCache *cache,
                                       const SjMsvcSpatialCell *cell)
{
  const uintptr_t u=(uintptr_t)cell;
  const unsigned primary=(unsigned)(((u>>5)^(u>>11)) & SJ_SRV_FE_CELL_SNAP_MASK);
  const SjSrvFeCellSnapSlot *s=cache->snaps;
  if(s[primary].cell==cell) return primary;
  if(s[primary^1u].cell==cell) return primary^1u;
  if(!s[primary].cell) return primary;
  if(!s[primary^1u].cell) return primary^1u;
  unsigned base=primary&~1u;
  return base+(s[base].pair_mru^1u);
}
static inline void fl_snap_used(FlSpatialCache *cache,unsigned index)
{
  cache->snaps[index&~1u].pair_mru=(uint8_t)(index&1u);
}
/* Opt 29 (Opt 75B-1): Monotonic tag-bloom & 256-bucket per-cell position epochs */
SJ_SRV_API uint32_t sj_srv_fe_pos_bucket(int32_t cx, int32_t cz)
{
  return (((uint32_t)cx * 73856093u) ^ ((uint32_t)cz * 19349663u)) & 255u;
}

SJ_SRV_API uint64_t sj_srv_fe_get_added_bloom(void)
{
  return fl_space.added;
}

SJ_SRV_API uint64_t sj_srv_fe_get_cell_epoch(void)
{
  return fl_space.epoch;
}

SJ_SRV_API uint32_t sj_srv_fe_get_pos_epoch(int32_t cx, int32_t cz)
{
  return fl_space.pos_epoch[sj_srv_fe_pos_bucket(cx, cz)];
}

SJ_SRV_API void sj_srv_fe_cell_snap_invalidate(void)
{
  _Static_assert(SJ_SRV_FE_CELL_SNAP_SLOTS == 64u, "one bit per pair");
  fl_space.epoch++;
  fl_space.added = 0ULL;
  /* Reset the exact same metadata for every pair populated since the
     last reset. Keep all buffers reserved until the owner retires. */
  uint32_t bits=fl_space.filled_pairs;
  fl_space.filled_pairs=0;
  while (bits) {
    unsigned pair=(unsigned)__builtin_ctz(bits);
    bits&=bits-1u;
    SjSrvFeCellSnapSlot *p=&fl_space.snaps[pair*2u];
    for (unsigned i=0;i!=2;++i) {
      p[i].pair_mru=0;
      p[i].cell=NULL;
      p[i].cell_begin=NULL;
      p[i].cell_end=NULL;
      p[i].epoch=0;
      p[i].pos_epoch=0;
      p[i].count=0;
    }
  }
}

SJ_SRV_API uint64_t sj_srv_fe_tag_bloom_hash(uint32_t tag)
{
  uint32_t h1 = tag * 0x9e3779b1u;
  uint32_t h2 = (tag ^ (tag >> 16)) * 0x85ebca6bu;
  return (1ULL << (h1 >> 26)) | (1ULL << (h2 >> 26));
}

SJ_SRV_API void sj_srv_fe_on_add_tag(uint32_t tag_hash)
{
  if (fl_tag_index) fl_space.versions[fl_presence_slot(tag_hash)]=++fl_space.add_clock;
  fl_space.added |= sj_srv_fe_tag_bloom_hash(tag_hash);
  if (__builtin_popcountll(fl_space.added) >= 8) {
#if !FL_ROLE_CLIENT
    /* A bloom rollover only drops snapshot-specific bits. The membership
     * proof still checks every queried add-version and the full live vector.
     * All real cell invalidations still advance the presence generation. */
    if(fl_groups_enabled && fl_tag_index)++fl_space.rollovers;
#endif /* FL_ROLE_CLIENT */
    fl_space.epoch++;
    fl_space.added = 0ULL;
  }
}

SJ_SRV_API void sj_srv_fe_on_remove_tag(void)
{
  /* Monotonic bloom invariant (Opt 75B-1): bloom64 remains a conservative
     superset of live tags; exact etags check guarantees 0 FP and 0 FN. */
}

/* Floor four grid coordinates with an exact comparison before truncation.
 * This also keeps INT32_MIN available as the unknown-position sentinel. */
static inline int fl_cells_in_range(__m128 f) {
  __m128 ab=_mm_andnot_ps(_mm_set1_ps(-0.0f),f);
  return _mm_movemask_ps(_mm_cmplt_ps(ab,_mm_set1_ps(2147483648.f)))==15;
}
static inline int fl_floor_cells(__m128 f,int32_t out[4]) {
  if (!fl_cells_in_range(f))return 0;
  __m128i t=_mm_cvttps_epi32(f);
  __m128i adjust=_mm_castps_si128(_mm_cmplt_ps(f,_mm_cvtepi32_ps(t)));
  _mm_storeu_si128((__m128i *)(void *)out,_mm_add_epi32(t,adjust));
  return 1;
}
/* The destination is usable only within one uninterrupted position update.
 * Packed floor uses the same binary32 divisions as the scalar hash. Reject
 * NaNs, infinity and out-of-range cells before conversion to an integer. */
typedef struct FlGridPoint { int32_t x,z; } FlGridPoint;
#if !FL_ROLE_CLIENT
FL_GLOBAL uint64_t fl_motion_joined,fl_motion_reused;
#endif
static inline FlGridPoint fl_note_move(float ox,float oz,float nx,float nz,float cell_sz)
{
  if (cell_sz>0.f && isfinite(cell_sz)) {
    __m128 f=_mm_div_ps(_mm_setr_ps(ox,oz,nx,nz),_mm_set1_ps(cell_sz));
    int32_t c[4];
    if (fl_floor_cells(f,c)) {
      fl_space.pos_epoch[sj_srv_fe_pos_bucket(c[0],c[1])]++;
      if (c[0]!=c[2] || c[1]!=c[3])
        fl_space.pos_epoch[sj_srv_fe_pos_bucket(c[2],c[3])]++;
      return (FlGridPoint){c[2],c[3]};
    }
  }
  ++fl_space.epoch;
  fl_space.added=0ULL;
  return (FlGridPoint){INT32_MIN,INT32_MIN};
}
SJ_SRV_API void sj_srv_fe_on_pos_change(float old_x, float old_z,
                                        float new_x, float new_z, float cell_sz)
{
  (void)fl_note_move(old_x,old_z,new_x,new_z,cell_sz);
}

SJ_SRV_API uint64_t sj_srv_fe_tags_bloom_mask(const uint32_t *tags, uint32_t n)
{
  uint64_t m = 0ULL;
  uint32_t i;
  if (!tags)
    return 0ULL;
  for (i = 0u; i < n; i++)
    m |= sj_srv_fe_tag_bloom_hash(tags[i]);
  return m;
}

SJ_SRV_API int sj_srv_fe_bloom_may_match(uint64_t ent_bloom,
                                         uint64_t must_mask,
                                         uint64_t oneof_mask,
                                         uint32_t n_oneof)
{
  if ((ent_bloom & must_mask) != must_mask)
    return 0;
  if (n_oneof == 1u) {
    if ((ent_bloom & oneof_mask) != oneof_mask)
      return 0;
  } else if (n_oneof > 1u) {
    if ((ent_bloom & oneof_mask) == 0ULL)
      return 0;
  }
  return 1;
}

static const SjMsvcSpatialCell *sj_srv_spatial_lower_bound(const SjMsvcSpatialCell *beg,
                                                           const SjMsvcSpatialCell *end,
                                                           int32_t cx, int32_t cz)
{
  size_t lo = 0u, hi = (end > beg) ? (size_t)(end - beg) : 0u;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    const SjMsvcSpatialCell *c = &beg[mid];
    if (c->cx < cx || (c->cx == cx && c->cz < cz))
      lo = mid + 1u;
    else
      hi = mid;
  }
  return beg + lo;
}

#if !FL_ROLE_CLIENT
#include "../../server/src/client_order.inc"
#endif
#if FL_ROLE_CLIENT
#include "../../client/src/tag_index.inc"
#else
#include "../../server/src/tag_index.inc"
#endif
/* Reject NaNs and cells outside signed range before any float-to-int
 * conversion. The strict upper bound leaves room for the loop increment. */
static inline int fl_grid_bounds(float x0,float z0,float x1,float z1) {
  __m128 cells=_mm_setr_ps(x0,z0,x1,z1);
  return fl_cells_in_range(cells);
}
SJ_SRV_API size_t sj_srv_fe_scan_cells_raw(const SjMsvcSpatialCell *cells_beg,
                                           const SjMsvcSpatialCell *cells_end,
                                           float cell_sz,
                                           float qx, float qy, float qz, float r,
                                           const uint32_t *must, uint32_t n_must,
                                           const uint32_t *cant, uint32_t n_cant,
                                           const uint32_t *oneof, uint32_t n_oneof,
                                           SjSrvFindEntItem *out_items,
                                           size_t max_items)
{
  float f_x0, f_z0, f_x1, f_z1, r2;
  int32_t min_cx, min_cz, max_cx, max_cz, cx;
  int check_circle;
  const SjMsvcSpatialCell *cur_beg = cells_beg;
  size_t total = 0u;
  int use_snap =
#ifdef FL_UNIT
      1;
#else
      g_srv_fe_inval_hooks_ok ? 1 : 0;
#endif
  uint64_t must_mask = 0ULL, oneof_mask = 0ULL, cant_mask = 0ULL;
  int has_must_or_oneof = (n_must != 0u || n_oneof != 0u) ? 1 : 0;

  if (!cells_beg || !cells_end || cells_beg >= cells_end || !(cell_sz > 0.0f) ||
      !isfinite(cell_sz) || !(r >= 0.0f) || !isfinite(qy))
    return 0u;

  f_x0 = (qx - r) / cell_sz;
  f_z0 = (qz - r) / cell_sz;
  f_x1 = (qx + r) / cell_sz;
  f_z1 = (qz + r) / cell_sz;
  if (!fl_grid_bounds(f_x0,f_z0,f_x1,f_z1))return 0u;
  min_cx = (int32_t)f_x0; if ((float)min_cx > f_x0) min_cx--;
  min_cz = (int32_t)f_z0; if ((float)min_cz > f_z0) min_cz--;
  max_cx = (int32_t)f_x1; if ((float)max_cx > f_x1) max_cx--;
  max_cz = (int32_t)f_z1; if ((float)max_cz > f_z1) max_cz--;

  if (min_cx > max_cx || min_cz > max_cz)
    return 0u;

  r2 = r * r;
  check_circle = (cell_sz <= 2.0f * r) ? 1 : 0;
  if (use_snap) {
    if (fl_space.last_size != cell_sz) {
      fl_space.last_size = cell_sz;
      fl_space.epoch++;
      fl_space.added = 0ULL;
    }
    if (n_must > 0u)  must_mask  = sj_srv_fe_tags_bloom_mask(must, n_must);
    if (n_oneof > 0u) oneof_mask = sj_srv_fe_tags_bloom_mask(oneof, n_oneof);
    if (n_cant > 0u)  cant_mask  = sj_srv_fe_tags_bloom_mask(cant, n_cant);
  }

  for (cx = min_cx; cx <= max_cx; cx++) {
    /* The preceding column has already consumed a sorted prefix. */
    const SjMsvcSpatialCell *cell=cur_beg;
    if(cell<cells_end && (cell->cx<cx || (cell->cx==cx && cell->cz<min_cz)))
      cell=sj_srv_spatial_lower_bound(cell+1,cells_end,cx,min_cz);
    if (cell >= cells_end)
      break;
    cur_beg = cell;
    if (cell->cx > max_cx)
      break;
    if (cell->cx > cx) {
      cx = cell->cx - 1;
      continue;
    }
    for (; cell < cells_end && cell->cx == cx && cell->cz <= max_cz; cell++) {
      void *const *ebeg;
      void *const *eend;
      if (check_circle) {
        float x0 = (float)cx * cell_sz;
        float x1 = x0 + cell_sz;
        float z0 = (float)cell->cz * cell_sz;
        float z1 = z0 + cell_sz;
        if (!((qx >= x0 && qx < x1) || (qz >= z0 && qz < z1))) {
          float px = (qx < x0) ? x0 : ((qx > x1) ? x1 : qx);
          float pz = (qz < z0) ? z0 : ((qz > z1) ? z1 : qz);
          float dx = qx - px;
          float dz = qz - pz;
          if (dx * dx + dz * dz > r2)
            continue;
        }
      }
      ebeg = cell->ents.begin;
      eend = cell->ents.end;
      if (use_snap && eend > ebeg) {
        size_t cnt_sz = (size_t)(eend - ebeg);
        if (fl_tag_index && has_must_or_oneof && cnt_sz>=24 && cnt_sz<=FL_EMPTY_MAX) {
          fl_filter_candidates+=cnt_sz;
          if (fl_exclude_cell(cell,must,n_must,oneof,n_oneof)) {
            fl_filter_excluded+=cnt_sz;
            continue;
          }
#if !FL_ROLE_CLIENT
          /* Iterate the live vector in its original order after conservative
           * group filtering. Every surviving member still gets an exact check. */
          if(fl_groups_enabled && (n_must || (n_oneof && n_oneof<=4u))){
            FlFilterBits plan;
            const uint64_t (*groups)[FL_TAG_STRIDE]=
                fl_group_filter(cell,cnt_sz,must,n_must,oneof,n_oneof,&plan);
            if(groups){
              size_t looked=0;
              // A missing forbidden bit can only remove an exact check.
              // Never subtract the mask from candidates. A removal or a
              // collision leaves a positive bit and requires live validation.
              unsigned slot=((uint32_t)cell->cx*17u+(uint32_t)cell->cz)&(FL_EMPTY_SLOTS-1u);
              unsigned id=n_cant==1u ? fl_presence_slot(*cant) : 0;
              int proof=n_cant==1u && fl_space.versions[id]<=fl_space.presence[slot].version;
              for(unsigned g=0;g<(cnt_sz+63u)/64u;g++){
                uint64_t check=proof ? groups[g][id&(FL_TAG_STRIDE-1u)] : UINT64_MAX;
                uint64_t candidates=fl_candidates64(groups[g],&plan);
                while(candidates){
                  unsigned pi=(g<<6)+(unsigned)__builtin_ctzll(candidates);
                  candidates&=candidates-1;
                  ++looked;
                  const uint8_t *ent=(const uint8_t*)ebeg[pi];
                  if(ent[0x20c]!=0u)continue;
                  float dx=qx-*(const float*)(ent+0x200);
                  float dy=qy-*(const float*)(ent+0x204);
                  float dz=qz-*(const float*)(ent+0x208);
                  float d2=dx*dx+dy*dy+dz*dz;
                  if(!(d2<=r2))continue;
                  const SjMsvcTagSet *ets=(const SjMsvcTagSet*)(ent+0x150);
                  uint32_t nc=(check>>(pi&63u))&1u ? n_cant : 0u;
                  if(!sj_srv_find_ent_match_tags_sse2(ets->data,ets->count,must,n_must,cant,nc,oneof,n_oneof))continue;
                  if(total<max_items){
                    out_items[total].dist2=d2;
                    out_items[total].guid=*(const uint32_t*)(ent+0x08);
                  }
                  ++total;
                }
              }
              ++fl_group_uses;
              fl_candidates+=cnt_sz;
              fl_not_selected+=cnt_sz-looked;
              continue;
            }
          }
#endif /* FL_ROLE_CLIENT */
        }
        if (cnt_sz >= 8u && cnt_sz <= SJ_SRV_FE_CELL_SNAP_MAX_ENT) {
          uint32_t cnt = (uint32_t)cnt_sz;
          uint32_t pbucket = sj_srv_fe_pos_bucket(cell->cx, cell->cz);
          uint32_t cur_pepoch = fl_space.pos_epoch[pbucket];
          unsigned si=fl_snap_choose(&fl_space,cell);
          SjSrvFeCellSnapSlot *sl = &fl_space.snaps[si];
          if (sl->cell == cell && sl->cell_begin == ebeg && sl->cell_end == eend &&
#if FL_ROLE_CLIENT
              sl->epoch == fl_space.epoch && sl->pos_epoch == cur_pepoch &&
              sl->count == cnt && sl->items &&
              fl_same_members(fl_space.snap_members[si],ebeg,cnt)) {
#else
              sl->epoch == fl_space.epoch && sl->count == cnt && sl->items &&
              (fl_tag_index || sl->pos_epoch == cur_pepoch) &&
              fl_same_members(fl_space.snap_members[si],ebeg,cnt)) {
            if(sl->pos_epoch!=cur_pepoch)
              fl_refresh_xyz(sl,ebeg,cnt,cur_pepoch);
#endif /* FL_ROLE_CLIENT */
            fl_snap_used(&fl_space,si);
            const SjSrvFePackedEnt *pitems = sl->items;
            uint64_t added_b = fl_space.added;
            /* Unfiltered and single negative queries need no general
               matcher setup. Missing either bit disproves the one tag.
               A possible hit still requires exact live membership. */
            if(!has_must_or_oneof && n_cant<=1u && fl_tag_index){
              for(uint32_t i=0;i<cnt;++i){
                const SjSrvFePackedEnt *pe=pitems+i;
                float dx=qx-pe->x,dy=qy-pe->y,dz=qz-pe->z;
                float d2=dx*dx+dy*dy+dz*dz;
                if(!(d2<=r2))continue;
                const uint8_t *ent=pe->ent;
                if(ent[0x20c])continue;
                if(n_cant && ((pe->bloom64|added_b)&cant_mask)==cant_mask){
                  const SjMsvcTagSet *ts=(const SjMsvcTagSet*)(ent+0x150);
                  if(sj_srv_find_ent_match_tags_sse2(ts->data,ts->count,cant,1,NULL,0,NULL,0))continue;
                }
                if(total<max_items)out_items[total]=(SjSrvFindEntItem){d2,pe->guid};
                ++total;
              }
              continue;
            }
            uint32_t pi;
            for (pi = 0u; pi < cnt; pi++) {
              const SjSrvFePackedEnt *pe = &pitems[pi];
              float dx = qx - pe->x;
              float dy = qy - pe->y;
              float dz = qz - pe->z;
              float d2 = dx * dx + dy * dy + dz * dz;
              uint64_t eff_bloom;
              if (!(d2 <= r2))
                continue;
              eff_bloom = pe->bloom64 | added_b;
              if (has_must_or_oneof &&
                  !sj_srv_fe_bloom_may_match(eff_bloom, must_mask, oneof_mask, n_oneof))
                continue;
              {
                const uint8_t *ent = pe->ent;
                if (ent[0x20c] != 0u)
                  continue;
                if (has_must_or_oneof || (n_cant != 0u && (eff_bloom & cant_mask) != 0ULL)) {
                  const SjMsvcTagSet *ets = (const SjMsvcTagSet *)(ent + 0x150);
                  uint32_t n_cant_eff = n_cant==1u ? ((eff_bloom & cant_mask)==cant_mask)
                                                    : ((eff_bloom & cant_mask) ? n_cant : 0u);
                  if (!sj_srv_find_ent_match_tags_sse2(ets->data, ets->count,
                                                       must, n_must, cant, n_cant_eff,
                                                       oneof, n_oneof))
                    continue;
                }
                if (total < max_items) {
                  out_items[total].dist2 = d2;
                  out_items[total].guid = pe->guid;
                }
                total++;
              }
            }
            continue;
          }
          if (cnt > sl->cap) fl_space_reserve(&fl_space,sl,cnt);
          if (sl->items && cnt <= sl->cap) {
            SjSrvFePackedEnt *pitems = sl->items;
            uint32_t pi;
            for (pi = 0u; pi < cnt; pi++) {
              const uint8_t *ent = (const uint8_t *)ebeg[pi];
              const SjMsvcTagSet *ets = (const SjMsvcTagSet *)(ent + 0x150);
              float ex = *(const float *)(ent + 0x200);
              float ey = *(const float *)(ent + 0x204);
              float ez = *(const float *)(ent + 0x208);
              uint32_t eguid = *(const uint32_t *)(ent + 0x08);
              uint64_t bloom = sj_srv_fe_tags_bloom_mask(ets->data, ets->count);
              if (pi + 4u < cnt) {
                const uint8_t *e4 = (const uint8_t *)ebeg[pi + 4u];
                __builtin_prefetch(e4 + 0x200, 0, 1);
                __builtin_prefetch(e4 + 0x150, 0, 1);
              }
              pitems[pi].x = ex;
              pitems[pi].y = ey;
              pitems[pi].z = ez;
              pitems[pi].guid = eguid;
              pitems[pi].bloom64 = bloom;
              pitems[pi].ent = ent;
              if (ent[0x20c] == 0u) {
                float dx = qx - ex;
                float dy = qy - ey;
                float dz = qz - ez;
                float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 <= r2) {
                  if (!has_must_or_oneof ||
                      sj_srv_fe_bloom_may_match(bloom, must_mask, oneof_mask, n_oneof)) {
                    int matched = 1;
                    if (has_must_or_oneof || (n_cant != 0u && (bloom & cant_mask) != 0ULL)) {
                      uint32_t n_cant_eff = ((bloom & cant_mask) == 0ULL) ? 0u : n_cant;
                      matched = sj_srv_find_ent_match_tags_sse2(
                          ets->data, ets->count, must, n_must, cant, n_cant_eff, oneof, n_oneof);
                    }
                    if (matched) {
                      if (total < max_items) {
                        out_items[total].dist2 = d2;
                        out_items[total].guid = eguid;
                      }
                      total++;
                    }
                  }
                }
              }
            }
            fl_snap_used(&fl_space,si);
            fl_space.filled_pairs |= UINT32_C(1) << (si >> 1);
            sl->cell = cell;
            sl->cell_begin = ebeg;
            sl->cell_end = eend;
            sl->epoch = fl_space.epoch;
            /* Vector length and storage can survive a member replacement. */
            memcpy(fl_space.snap_members[si],ebeg,cnt*sizeof(void *));
            sl->pos_epoch = cur_pepoch;
            sl->count = cnt;
            continue;
          }
        }
      }
      {
        void *const *it;
        for (it = ebeg; it < eend; it++) {
          const uint8_t *ent = (const uint8_t *)(*it);
          float dx, dy, dz, d2;
          const SjMsvcTagSet *ets;
          if (ent[0x20c] != 0u)
            continue;
          dx = qx - *(const float *)(ent + 0x200);
          dy = qy - *(const float *)(ent + 0x204);
          dz = qz - *(const float *)(ent + 0x208);
          d2 = dx * dx + dy * dy + dz * dz;
          if (!(d2 <= r2))
            continue;
          ets = (const SjMsvcTagSet *)(ent + 0x150);
          if (!sj_srv_find_ent_match_tags_sse2(ets->data, ets->count,
                                               must, n_must, cant, n_cant,
                                               oneof, n_oneof))
            continue;
          if (total < max_items) {
            out_items[total].dist2 = d2;
            out_items[total].guid = *(const uint32_t *)(ent + 0x08);
          }
          total++;
        }
      }
    }
    cur_beg=cell;
  }
  return total;
}

static inline __attribute__((always_inline)) void fl_visit_grid(
    void *sh,const float *center2,float radius,void *ctx,srv_spatial_vis_fn visitor,
    float cell_sz,int32_t min_cx,int32_t min_cz,int32_t max_cx,int32_t max_cz,int wide) {
  const uint8_t *s=(const uint8_t *)sh;
  /* Hint only. No cell pointer is carried over a visitor callback. */
  size_t prior=SIZE_MAX;
  int32_t prior_x=0,prior_z=0;
  int skip_circle_test = (cell_sz > radius * 2.0f);
  int use_sse2_vis = (g_srv_vec_insert_n != NULL && ctx != NULL);
  SjMsvcPtrVec *results = NULL;
  const uint32_t *must_d = NULL, *cant_d = NULL, *oneof_d = NULL;
  uint32_t must_n = 0u, cant_n = 0u, oneof_n = 0u;
  float px = 0.0f, py = 0.0f, pz = 0.0f, r2 = 0.0f;
  int32_t ix, iz;

  if (use_sse2_vis) {
    const uint8_t *c = (const uint8_t *)ctx;
    const SjMsvcTagSet *ts_must  = *(const SjMsvcTagSet *const *)(c + 0x08);
    const SjMsvcTagSet *ts_oneof = *(const SjMsvcTagSet *const *)(c + 0x10);
    const SjMsvcTagSet *ts_cant  = *(const SjMsvcTagSet *const *)(c + 0x18);
    const float *pos = *(const float *const *)(c + 0x28);
    results = *(SjMsvcPtrVec *const *)(c + 0x00);
    r2 = *(const float *)(c + 0x20);
    if (results && pos) {
      px = pos[0]; py = pos[1]; pz = pos[2];
      if (ts_must  && ts_must->count  > 0u) { must_d  = ts_must->data;  must_n  = ts_must->count; }
      if (ts_cant  && ts_cant->count  > 0u) { cant_d  = ts_cant->data;  cant_n  = ts_cant->count; }
      if (ts_oneof && ts_oneof->count > 0u) { oneof_d = ts_oneof->data; oneof_n = ts_oneof->count; }
    } else {
      use_sse2_vis = 0;
    }
  }

  for (ix = min_cx; ix <= max_cx; ix++) {
    for (iz = min_cz; iz <= max_cz; iz++) {
      const SjMsvcSpatialCell *cbegin;
      const SjMsvcSpatialCell *cend;
      const SjMsvcSpatialCell *cell;

      if (!wide) {
        /* For a tiny rectangle the geometric test can avoid the lookup.
         * Preserve the original sequence and O(1) hot cell cache. */
        if (!skip_circle_test) {
          float x0=(float)ix*cell_sz, z0=(float)iz*cell_sz;
          if (!g_srv_cell_circle_fn(sh,center2,radius,x0,z0,x0+cell_sz,z0+cell_sz))continue;
        }
        cbegin=*(const SjMsvcSpatialCell *const *)(s+0x08);
        cend=*(const SjMsvcSpatialCell *const *)(s+0x10);
        if (!cbegin || !cend || cbegin>=cend)return;
        cell=sj_srv_sh_cell_ht64_find(&g_srv_sh_cell_ht64,sh,cbegin,cend,ix,iz);
        if (!cell)continue;
      } else {
        /* In a sorted cell vector an unchanged predecessor proves the
         * lower bound. If the vector moved, revalidate against its live
         * count and coordinates. A hint can never hide a new member. */
        cbegin=*(const SjMsvcSpatialCell *const *)(s+0x08);
        cend=*(const SjMsvcSpatialCell *const *)(s+0x10);
        if (!cbegin || !cend || cbegin>=cend)return;
        cell=cbegin;
        if (prior<(size_t)(cend-cbegin) && cbegin[prior].cx==prior_x && cbegin[prior].cz==prior_z)
          cell=cbegin+prior+1;
        if (cell<cend && (cell->cx<ix || (cell->cx==ix && cell->cz<iz)))
          cell=sj_srv_spatial_lower_bound(cell+1,cend,ix,iz);
        if (cell==cend || cell->cx>max_cx)return;
        if (cell->cx!=ix) {
          ix=cell->cx;
          if (cell->cz<min_cz) {
            iz=min_cz-1;
            continue;
          }
        }
        if (cell->cz>max_cz)break;
        iz=cell->cz;
        prior=(size_t)(cell-cbegin);prior_x=ix;prior_z=iz;
        if (!skip_circle_test) {
          float x0=(float)ix*cell_sz, z0=(float)iz*cell_sz;
          if (!g_srv_cell_circle_fn(sh,center2,radius,x0,z0,x0+cell_sz,z0+cell_sz))continue;
        }
      }

      /* Zero-copy direct iteration over cell->ents + Opt 8 v4 inline SSE2 tag matcher
         (eliminates per-cell std::vector copy AND per-entity visitor/HasTag calls). */
      if (use_sse2_vis) {
        void **it  = cell->ents.begin;
        void **end = cell->ents.end;
        for (; it != end; it++) {
#if !FL_ROLE_CLIENT
          /* The two tie-order searches traverse cold engine objects.
           * Prefetch only within this live vector, never from the snapshot.
           * No speculative tag-buffer dereference or result writes. */
          if (end-it>8) {
            const uintptr_t look=(uintptr_t)it[8];
            if (look) {
              __builtin_prefetch((const void *)(look+0x200u),0,3);
              __builtin_prefetch((const void *)(look+0x150u),0,3);
              __builtin_prefetch((const void *)(look+8u),0,2);
            }
          }
#endif
          void *ent_p = *it;
          const uint8_t *ent = (const uint8_t *)ent_p;
          float dx, dy, dz, d2;
          const SjMsvcTagSet *ets;
          if (ent[0x20c] != 0u)
            continue;
          dx = px - *(const float *)(ent + 0x200);
          dy = py - *(const float *)(ent + 0x204);
          dz = pz - *(const float *)(ent + 0x208);
          d2 = dx * dx + dy * dy + dz * dz;
          if (!(d2 <= r2))
            continue;
          ets = (const SjMsvcTagSet *)(ent + 0x150);
#if FL_ROLE_CLIENT
          if (!sj_srv_find_ent_match_tags_sse2(ets->data, ets->count,
                                               must_d, must_n,
                                               cant_d, cant_n,
                                               oneof_d, oneof_n))
#else
          if (!fl_native_match_tags(ets->data,ets->count,must_d,must_n,
                                    cant_d,cant_n,oneof_d,oneof_n))
#endif
            continue;
          if (results->end < results->cap) {
            *results->end++ = ent_p;
          } else {
            g_srv_vec_insert_n(results, results->end, 1u, &ent_p);
          }
        }
      } else {
        void **it  = cell->ents.begin;
        void **end = cell->ents.end;
        for (; it != end; it++) {
          if (!visitor(ctx, *it))
            return;
        }
      }
    }
  }
}

static void sj_srv_spatial_query_impl(void *sh, const float *center2,
                                      float radius, void *ctx,
                                      srv_spatial_vis_fn visitor)
{
  const uint8_t *s = (const uint8_t *)sh;
  float cell_sz = *(const float *)(s + 0x38);
  float cx0 = center2[0], cz0 = center2[1];
  if (!(cell_sz>0.f) || !isfinite(cell_sz) || !(radius>=0.f))return;
  __m128 f=_mm_div_ps(_mm_setr_ps(cx0-radius,cz0-radius,cx0+radius,cz0+radius),
                      _mm_set1_ps(cell_sz));
  int32_t bounds[4];
  if (!fl_floor_cells(f,bounds))return;
  int32_t min_cx=bounds[0],min_cz=bounds[1],max_cx=bounds[2],max_cz=bounds[3];
  /* The compact hash wins for very small, dense rectangles. */
  const int wide=(radius>=3.5f*cell_sz);
  if (wide)fl_visit_grid(sh,center2,radius,ctx,visitor,cell_sz,min_cx,min_cz,max_cx,max_cz,1);
  else fl_visit_grid(sh,center2,radius,ctx,visitor,cell_sz,min_cx,min_cz,max_cx,max_cz,0);
}

static void sj_srv_spatial_query_cached(void *sh, const float *center2,
                                        float radius, void *ctx)
{
  sj_srv_spatial_query_impl(sh, center2, radius, ctx, g_srv_spatial_vis_cached);
}

static void sj_srv_spatial_query_raw(void *sh, const float *center2,
                                     float radius, void *ctx)
{
  sj_srv_spatial_query_impl(sh, center2, radius, ctx, g_srv_spatial_vis_raw);
}

