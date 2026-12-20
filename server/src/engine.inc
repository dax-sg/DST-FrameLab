/* Derived from f1sherb0y/StarveJIT, v1.1.4, commit 6f3672b, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
FL_GLOBAL uint64_t g_srv_fe_cell_epoch FL_INIT(1ULL);
FL_GLOBAL uint64_t g_srv_fe_added_bloom FL_INIT(0ULL);
FL_GLOBAL uint32_t g_srv_fe_pos_epoch[256];
FL_GLOBAL uint64_t fl_add_versions[4096], fl_add_clock, fl_tag_rollovers;
static inline unsigned fl_presence_slot(uint32_t tag) {return (tag*2654435761u)>>20;}
FL_GLOBAL float    g_srv_fe_last_cell_sz FL_INIT(0.0f);
FL_GLOBAL int      g_srv_fe_inval_hooks_ok FL_INIT(0);
typedef void (*srv_sim_update_gc_fn)(void *sim);
static srv_sim_update_gc_fn g_srv_orig_update_gc = NULL;
static void sj_srv_sim_update_gc_hook(void *sim)
{
  if (sim) {
    lua_State *L = *(lua_State *const *)((const uint8_t *)sim + 0xb0);
    if (g_srv_rvas->is_client && !sj_srv_is_pure_client())
      g_srv_opt2_host_dirty = 1;
    if (g_srv_sim_gc_client_cb)
      g_srv_sim_gc_client_cb(sim, L);
  }
  g_srv_orig_update_gc(sim);
}

static int sj_srv_install_client_clock(void)
{
  static const uint8_t sig_upd_gc[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83,
    0xec, 0x20, 0x45, 0x33, 0xc0, 0x48, 0x8b, 0xf9
  };
  uintptr_t orig = 0;

  if (!sj_srv_install_detour(g_srv_rvas->core.sim_update_gc, sig_upd_gc, sizeof(sig_upd_gc), 10,
                             (uintptr_t)sj_srv_sim_update_gc_hook, &orig,
                             "cSimulation::UpdateGC"))
    return 0;
  g_srv_orig_update_gc = (srv_sim_update_gc_fn)orig;
  return 1;
}

/* =========================================================================
** Opt 3: SSE2 Matrix4x4::Multiply & Matrix4x4::Transpose
** ========================================================================= */

SJ_SRV_API float *sj_srv_mat4_mul(float *out, const float *a, const float *b)
{
  __m128 b0 = _mm_loadu_ps(b + 0);
  __m128 b1 = _mm_loadu_ps(b + 4);
  __m128 b2 = _mm_loadu_ps(b + 8);
  __m128 b3 = _mm_loadu_ps(b + 12);

  __m128 a0 = _mm_loadu_ps(a + 0);
  __m128 a1 = _mm_loadu_ps(a + 4);
  __m128 a2 = _mm_loadu_ps(a + 8);
  __m128 a3 = _mm_loadu_ps(a + 12);

  __m128 r0 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(3,3,3,3)), b3));

  __m128 r1 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(3,3,3,3)), b3));

  __m128 r2 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(3,3,3,3)), b3));

  __m128 r3 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(3,3,3,3)), b3));

  _mm_storeu_ps(out + 0, r0);
  _mm_storeu_ps(out + 4, r1);
  _mm_storeu_ps(out + 8, r2);
  _mm_storeu_ps(out + 12, r3);
  return out;
}

SJ_SRV_API float *sj_srv_mat4_transpose(float *out, const float *in)
{
  __m128 r0 = _mm_loadu_ps(in + 0);
  __m128 r1 = _mm_loadu_ps(in + 4);
  __m128 r2 = _mm_loadu_ps(in + 8);
  __m128 r3 = _mm_loadu_ps(in + 12);

  _MM_TRANSPOSE4_PS(r0, r1, r2, r3);

  _mm_storeu_ps(out + 0, r0);
  _mm_storeu_ps(out + 4, r1);
  _mm_storeu_ps(out + 8, r2);
  _mm_storeu_ps(out + 12, r3);
  return out;
}

static int sj_srv_install_opt3_mat4(int *out_mul, int *out_tr)
{
  static const uint8_t sig_mul[16] = {
    0x4c, 0x8b, 0xdc, 0x48, 0x81, 0xec, 0xb8, 0x00,
    0x00, 0x00, 0xf3, 0x0f, 0x10, 0x5a, 0x34, 0xf3
  };
  static const uint8_t sig_tr[16] = {
    0x4c, 0x8b, 0xdc, 0x48, 0x81, 0xec, 0x98, 0x00,
    0x00, 0x00, 0x8b, 0x02, 0xf3, 0x0f, 0x10, 0x6a
  };
  uintptr_t orig_mul = 0, orig_tr = 0;

  *out_mul = sj_srv_install_detour(g_srv_rvas->core.mat4_mul, sig_mul, sizeof(sig_mul), 10,
                                   (uintptr_t)sj_srv_mat4_mul, &orig_mul,
                                   "Matrix4x4::Multiply");
  *out_tr  = sj_srv_install_detour(g_srv_rvas->core.mat4_transpose, sig_tr, sizeof(sig_tr), 10,
                                   (uintptr_t)sj_srv_mat4_transpose, &orig_tr,
                                   "Matrix4x4::Transpose");
  return (*out_mul || *out_tr);
}

/* =========================================================================
** Opt 4: Branchless Inline ASCII Klei StringHash (0x362540)
** ========================================================================= */

SJ_SRV_API uint32_t sj_srv_string_hash(const char *s)
{
  uint32_t h = 0;
  if (!s)
    return 0;
  for (;;) {
    int8_t sc = (int8_t)(*s++);
    if (sc == 0)
      break;
    int32_t c = (int32_t)sc;
    if ((uint32_t)(c - 'A') <= (uint32_t)('Z' - 'A'))
      c += 32;
    h = h * 0x1003fU + (uint32_t)c;
  }
  return h;
}

SJ_SRV_API uint32_t sj_srv_string_hash_len(const char *s, size_t len)
{
  uint32_t h = 0;
  size_t i;
  if (!s)
    return 0;
  for (i = 0; i < len; i++) {
    int8_t sc = (int8_t)s[i];
    if (sc == 0)
      break;
    int32_t c = (int32_t)sc;
    if ((uint32_t)(c - 'A') <= (uint32_t)('Z' - 'A'))
      c += 32;
    h = h * 0x1003fU + (uint32_t)c;
  }
  return h;
}

/* =========================================================================
** Opt 32 (Wave 12): GCstr-Aware 1024-Slot Flat Klei StringHash Cache
**   Keyed by LuaJIT GCstr::hash & 1023u, verified via exact len + memcmp
**   against an inline 48B copy (100% GC-ABA safe with zero GC hooks!).
** ========================================================================= */
#define SJ_SRV_GCSTR_HCACHE_SLOTS 1024u
#define SJ_SRV_GCSTR_HCACHE_MASK  (SJ_SRV_GCSTR_HCACHE_SLOTS - 1u)
#define SJ_SRV_GCSTR_HCACHE_MAXL  48u

typedef struct SjSrvGcStrHashSlot {
  uint32_t lj_hash;
  uint32_t len;
  uint32_t klei_hash;
  uint8_t  valid;
  uint8_t  pad[3];
  char     bytes[SJ_SRV_GCSTR_HCACHE_MAXL];
} SjSrvGcStrHashSlot;

static SjSrvGcStrHashSlot g_srv_gcstr_hcache[SJ_SRV_GCSTR_HCACHE_SLOTS];

SJ_SRV_API void sj_srv_gcstr_hcache_reset(void)
{
  memset(g_srv_gcstr_hcache, 0, sizeof(g_srv_gcstr_hcache));
}

SJ_SRV_API uint32_t sj_srv_gcstr_klei_hash_raw(uint32_t lj_hash, const char *s,
                                               uint32_t len, int *out_hit)
{
  if (out_hit) *out_hit = 0;
  if (!s) return 0u;
  if (__builtin_expect(len <= SJ_SRV_GCSTR_HCACHE_MAXL, 1)) {
    SjSrvGcStrHashSlot *sl = &g_srv_gcstr_hcache[lj_hash & SJ_SRV_GCSTR_HCACHE_MASK];
    if (__builtin_expect(sl->valid != 0u && sl->lj_hash == lj_hash &&
                         sl->len == len &&
                         (len == 0u || memcmp(sl->bytes, s, len) == 0), 1)) {
      if (out_hit) *out_hit = 1;
      return sl->klei_hash;
    }
    {
      uint32_t kh = sj_srv_string_hash_len(s, len);
      sl->lj_hash = lj_hash;
      sl->len = len;
      sl->klei_hash = kh;
      if (len > 0u) memcpy(sl->bytes, s, len);
      sl->valid = 1u;
      return kh;
    }
  }
  return sj_srv_string_hash_len(s, len);
}

static inline uint32_t sj_srv_gcstr_klei_hash(const GCstr *gs)
{
  if (!gs) return 0u;
  return sj_srv_gcstr_klei_hash_raw(gs->hash, strdata(gs), gs->len, NULL);
}

/* A checked hit is a byte-for-byte match to a nul-free string. The raw
 * hash cache also serves APIs accepting arbitrary bytes; those insertions
 * reset valid to 1 and cannot be promoted until the text check succeeds. */
static inline int fl_checked_tag_bytes(uint32_t lj_hash,const char *s,uint32_t len,uint32_t *out)
{
  SjSrvGcStrHashSlot *slot=&g_srv_gcstr_hcache[lj_hash & SJ_SRV_GCSTR_HCACHE_MASK];
  if (len<=SJ_SRV_GCSTR_HCACHE_MAXL && slot->valid==2u && slot->lj_hash==lj_hash &&
      slot->len==len && (!len || !memcmp(slot->bytes,s,len))) {
    *out=slot->klei_hash;
    return 1;
  }
  if (memchr(s,0,len))return 0;
  *out=sj_srv_gcstr_klei_hash_raw(lj_hash,s,len,NULL);
  if (len<=SJ_SRV_GCSTR_HCACHE_MAXL)slot->valid=2u;
  return 1;
}
static inline int fl_checked_tag(const GCstr *s,uint32_t *out) {
  return fl_checked_tag_bytes(s->hash,strdata(s),s->len,out);
}

/* For StarveJIT Direct-Bridge SJ_DARG_STR_PTR / SJ_DARG_OPT_STR_PTR leaves:
** s is GUARANTEED to be strdata(GCstr *), so (const GCstr *)s - 1 is valid! */
static inline uint32_t sj_srv_strptr_klei_hash(const char *s)
{
  if (!s) return 0u;
  return sj_srv_gcstr_klei_hash(((const GCstr *)s) - 1);
}

static int sj_srv_install_opt4_strhash(void)
{
  static const uint8_t sig_hash[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xec, 0x20, 0x0f, 0xbe, 0x01, 0x33, 0xdb, 0x48
  };
  uintptr_t orig = 0;
  return sj_srv_install_detour(g_srv_rvas->core.string_hash, sig_hash, sizeof(sig_hash), 10,
                               (uintptr_t)sj_srv_string_hash, &orig,
                               "Klei::StringHash");
}

/* =========================================================================
** Opt 5: cEntityManager::PostUpdateComponents O(1) Filter + Noop Skip
** ========================================================================= */

static inline size_t sj_srv_pu_hash_idx(uintptr_t ptr, size_t mask)
{
  uint64_t h = (uint64_t)ptr * 11400714819323198485ULL;
  h ^= h >> 32;
  return (size_t)h & mask;
}

static void sj_srv_pu_build_filter(const SjMsvcPtrVec *filter,
                                   uintptr_t *stack_buf, size_t stack_cap,
                                   uintptr_t **out_ht, size_t *out_mask,
                                   int *out_heap, int *out_has_null,
                                   void ***out_fbegin, void ***out_fend,
                                   size_t *out_cnt)
{
  void **fb = filter->begin;
  void **fe = filter->end;
  size_t n = (fe > fb) ? (size_t)(fe - fb) : 0;
  size_t cap, mask, i;
  uintptr_t *ht;

  *out_fbegin = fb;
  *out_fend = fe;
  *out_cnt = n;
  *out_has_null = 0;

  if (n <= 4) {
    if (*out_heap) {
      free(*out_ht);
      *out_heap = 0;
    }
    *out_ht = NULL;
    *out_mask = 0;
    return;
  }

  cap = 16;
  while (cap < n * 2)
    cap <<= 1;

  if (cap <= stack_cap) {
    if (*out_heap) {
      free(*out_ht);
      *out_heap = 0;
    }
    ht = stack_buf;
    memset(ht, 0, cap * sizeof(uintptr_t));
  } else {
    if (*out_heap)
      free(*out_ht);
    ht = (uintptr_t *)calloc(cap, sizeof(uintptr_t));
    if (!ht) {
      *out_ht = NULL;
      *out_mask = 0;
      *out_heap = 0;
      return;
    }
    *out_heap = 1;
  }

  mask = cap - 1;
  for (i = 0; i < n; i++) {
    uintptr_t k = (uintptr_t)fb[i];
    size_t idx;
    if (k == 0) {
      *out_has_null = 1;
      continue;
    }
    idx = sj_srv_pu_hash_idx(k, mask);
    while (ht[idx] != 0 && ht[idx] != k)
      idx = (idx + 1) & mask;
    ht[idx] = k;
  }

  *out_ht = ht;
  *out_mask = mask;
}

/* Opt 30 (Opt 75B-2): O(K) Entity-Driven Filtered PostUpdateComponents Gate.
** When filter != NULL, fcnt is small relative to non-noop world pool size, and
** every non-noop pool is an unsplit SoundEmitter or Follower pool (pool[0x50]==0),
** iterate ONLY the fcnt entities in filter instead of walking 30,000 world comps! */
static int g_srv_pu_ent_driven_ok = 0;

SJ_SRV_API int sj_srv_pu_can_use_entity_driven(const uint8_t *const *pools_beg,
                                               const uint8_t *const *pools_end,
                                               size_t fcnt,
                                               const void *noop_fn,
                                               const void *se_vtbl,
                                               const void *fol_vtbl,
                                               const void *out_target_vtbls[2],
                                               int *out_n_targets)
{
  size_t total_non_noop = 0u;
  int n_targets = 0;
  const uint8_t *const *pit;

  if (out_n_targets) *out_n_targets = 0;
  if (!pools_beg || pools_beg >= pools_end || fcnt == 0u || !out_target_vtbls || !out_n_targets)
    return 0;

  for (pit = pools_beg; pit < pools_end; pit++) {
    const uint8_t *pool = *pit;
    void *const *it;
    void *const *end;
    const void *c0;
    const void *vt0;
    const void *fn0;
    int already = 0, ti;

    if (!pool) continue;
    if (pool[0x50] != 0u) {
      it  = *(void *const *const *)(pool + 0x30);
      end = *(void *const *const *)(pool + 0x38);
    } else {
      it  = *(void *const *const *)(pool + 0x10);
      end = *(void *const *const *)(pool + 0x18);
    }
    if (!it || it >= end)
      continue;
    c0 = *it;
    if (!c0) return 0;
    vt0 = *(const void *const *)c0;
    if (!vt0) return 0;
    fn0 = ((void *const *)vt0)[4]; /* +0x20: Component::PostUpdate */
    if (fn0 == noop_fn)
      continue;
    /* Only fast-path unsplit SoundEmitter / Follower pools (pool[0x50] == 0). */
    if (pool[0x50] != 0u)
      return 0;
    if (vt0 != se_vtbl && vt0 != fol_vtbl)
      return 0;
    total_non_noop += (size_t)(end - it);
    for (ti = 0; ti < n_targets; ti++) {
      if (out_target_vtbls[ti] == vt0) { already = 1; break; }
    }
    if (!already) {
      if (n_targets >= 2) return 0;
      out_target_vtbls[n_targets++] = vt0;
    }
  }
  if (n_targets == 0 || fcnt * 8u >= total_non_noop)
    return 0;
  *out_n_targets = n_targets;
  return 1;
}

static void sj_srv_post_update_components(void *mgr, const SjMsvcPtrVec *filter)
{
  typedef void (*post_update_fn)(void *comp);
  uint8_t *m = (uint8_t *)mgr;
  void *noop_fn = (void *)(g_srv_base + g_srv_rvas->core.comp_postupdate_noop);
  void **pool_it;
  uintptr_t stack_ht[256];
  uintptr_t *ht = NULL;
  size_t ht_mask = 0;
  int ht_heap = 0;
  int has_null = 0;
  void **fbegin = NULL;
  void **fend = NULL;
  size_t fcnt = 0;

  m[0x268] = 0;
  pool_it = *(void ***)(m + 0xa0);
  if (pool_it == *(void ***)(m + 0xa8)) {
    m[0x268] = 1;
    return;
  }

  if (filter) {
    /* Opt 30 (Opt 75B-2): O(K) entity-driven fast path when filter is small. */
    void **fb0 = filter->begin;
    void **fe0 = filter->end;
    size_t fn0 = (fe0 > fb0) ? (size_t)(fe0 - fb0) : 0u;
    if (fn0 == 0u) {
      m[0x268] = 1;
      return;
    }
    if (g_srv_pu_ent_driven_ok && fn0 <= 64u) {
      const void *se_vtbl  = (const void *)(g_srv_base + g_srv_rvas->core.vtbl_soundemitter);
      const void *fol_vtbl = (const void *)(g_srv_base + g_srv_rvas->core.vtbl_follower);
      const void *targets[2] = { NULL, NULL };
      int n_targets = 0;
      if (sj_srv_pu_can_use_entity_driven(
              *(const uint8_t *const *const *)(m + 0xa0),
              *(const uint8_t *const *const *)(m + 0xa8),
              fn0, noop_fn, se_vtbl, fol_vtbl, targets, &n_targets)) {
        int ti;
        fbegin = fb0;
        fend   = fe0;
        fcnt   = fn0;
        for (ti = 0; ti < n_targets && fcnt > 0u; ti++) {
          const void *tvtbl = targets[ti];
          post_update_fn pfn = (post_update_fn)((void *const *)tvtbl)[4];
          int is_fol = (tvtbl == fol_vtbl) ? 1 : 0;
          size_t fi;
          for (fi = 0u; fi < fcnt; fi++) {
            uint8_t *ent = (uint8_t *)fbegin[fi];
            size_t dj;
            int dup = 0;
            uint8_t *const *cb;
            uint8_t *const *ce;
            if (!ent || *(const uint32_t *)(ent + 0x08) == UINT32_MAX) continue;
            for (dj = 0u; dj < fi; dj++) {
              if (fbegin[dj] == (void *)ent) { dup = 1; break; }
            }
            if (dup) continue;
            cb = *(uint8_t *const *const *)(ent + 0x100);
            ce = *(uint8_t *const *const *)(ent + 0x108);
            for (; cb < ce; cb++) {
              uint8_t *comp = *cb;
              if (comp && *(const void *const *)comp == tvtbl) {
                /* Follower::PostUpdate (0x0aaaa0) early-outs if [comp+0x60]==NULL. */
                if (is_fol && *(const void *const *)(comp + 0x60) == NULL)
                  continue;
                pfn(comp);
                if (filter->begin != fbegin || filter->end != fend) {
                  fbegin = filter->begin;
                  fend   = filter->end;
                  fcnt   = (fend > fbegin) ? (size_t)(fend - fbegin) : 0u;
                  if (fcnt == 0u) break;
                }
              }
            }
            if (fcnt == 0u) break;
          }
        }
        m[0x268] = 1;
        return;
      }
    }

    sj_srv_pu_build_filter(filter, stack_ht, 256,
                           &ht, &ht_mask, &ht_heap, &has_null,
                           &fbegin, &fend, &fcnt);
    if (fcnt == 0) {
      m[0x268] = 1;
      return;
    }
  }

  for (; pool_it != *(void ***)(m + 0xa8); pool_it++) {
    uint8_t *pool = (uint8_t *)(*pool_it);
    void **it, **end;

    if (pool[0x50] != 0) {
      it  = *(void ***)(pool + 0x30);
      end = *(void ***)(pool + 0x38);
    } else {
      it  = *(void ***)(pool + 0x10);
      end = *(void ***)(pool + 0x18);
    }

    for (; it != end; it++) {
      uint8_t *comp = (uint8_t *)(*it);
      void *const *vtbl = *(void *const *const *)comp;
      void *fn = vtbl[4]; /* +0x20: Component::PostUpdate */

      if (fn == noop_fn)
        continue;

      if (filter) {
        uintptr_t ent = *(const uintptr_t *)(comp + 0x18);
        int found = 0;
        if (fcnt <= 4) {
          size_t k;
          for (k = 0; k < fcnt; k++) {
            if ((uintptr_t)fbegin[k] == ent) {
              found = 1;
              break;
            }
          }
        } else if (ht) {
          if (ent == 0) {
            found = has_null;
          } else {
            size_t idx = sj_srv_pu_hash_idx(ent, ht_mask);
            while (ht[idx] != 0) {
              if (ht[idx] == ent) {
                found = 1;
                break;
              }
              idx = (idx + 1) & ht_mask;
            }
          }
        } else {
          void **p;
          for (p = fbegin; p != fend; p++) {
            if ((uintptr_t)(*p) == ent) {
              found = 1;
              break;
            }
          }
        }
        /* Match the filtered entity loop when the pool scan is selected. */
        if (!found || (ent && *(const uint32_t *)(ent + 0x08) == UINT32_MAX))
          continue;
      }

      ((post_update_fn)fn)(comp);

      if (filter && (filter->begin != fbegin || filter->end != fend)) {
        sj_srv_pu_build_filter(filter, stack_ht, 256,
                               &ht, &ht_mask, &ht_heap, &has_null,
                               &fbegin, &fend, &fcnt);
        if (fcnt == 0)
          break;
      }
    }
    if (filter && fcnt == 0)
      break;
  }

  if (ht_heap)
    free(ht);
  m[0x268] = 1;
}

static int sj_srv_install_opt5_postupdate(void)
{
  static const uint8_t sig_pu[16] = {
    0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74,
    0x24, 0x20, 0x41, 0x54, 0x48, 0x83, 0xec, 0x20
  };
  static const uint8_t sig_noop[8] = {
    0xc2, 0x00, 0x00, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc
  };
  static const uint8_t sig_se_pu[16] = {
    0x41, 0x56, 0x48, 0x81, 0xec, 0xb0, 0x00, 0x00,
    0x00, 0x4c, 0x8b, 0xf1, 0x48, 0x83, 0xc1, 0x40
  };
  static const uint8_t sig_fol_pu[16] = {
    0x40, 0x53, 0x48, 0x81, 0xec, 0xb0, 0x00, 0x00,
    0x00, 0x48, 0x83, 0x79, 0x60, 0x00, 0x48, 0x8b
  };
  uintptr_t orig = 0;

  if (!sj_srv_verify_bytes(g_srv_rvas->core.comp_postupdate_noop, sig_noop, sizeof(sig_noop),
                           "Component::PostUpdate_noop"))
    return 0;
  if (sj_srv_verify_vtable_slot(g_srv_rvas->core.vtbl_soundemitter, 4, g_srv_rvas->core.fn_soundemitter_pu, "SoundEmitter::PostUpdate") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->core.vtbl_follower, 4, g_srv_rvas->core.fn_follower_pu, "Follower::PostUpdate") &&
      sj_srv_verify_bytes(g_srv_rvas->core.fn_soundemitter_pu, sig_se_pu, sizeof(sig_se_pu), "SoundEmitter::PostUpdate_sig") &&
      sj_srv_verify_bytes(g_srv_rvas->core.fn_follower_pu, sig_fol_pu, sizeof(sig_fol_pu), "Follower::PostUpdate_sig")) {
    g_srv_pu_ent_driven_ok = 1;
  }
  return sj_srv_install_detour(g_srv_rvas->core.entmgr_postupdate, sig_pu, sizeof(sig_pu), 10,
                               (uintptr_t)sj_srv_post_update_components, &orig,
                               "cEntityManager::PostUpdateComponents");
}

/* =========================================================================
** Opt 6: cEntityManager::GetEntityByGUID Fast Binary Search (0x10f250)
** ========================================================================= */

SJ_SRV_API void *sj_srv_search_entity_vec(uint8_t *const *begin,
                                          uint8_t *const *end,
                                          uint32_t guid)
{
  size_t lo = 0;
  size_t hi = (end > begin) ? (size_t)(end - begin) : 0;

  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    uint32_t g = *(const uint32_t *)(begin[mid] + 0x08);
    if (g < guid)
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo < (size_t)(end - begin)) {
    uint8_t *ent = begin[lo];
    if (*(const uint32_t *)(ent + 0x08) == guid)
      return ent;
  }
  return NULL;
}

static void *sj_srv_get_entity_by_guid(const void *mgr, uint32_t guid)
{
  const uint8_t *m = (const uint8_t *)mgr;
  uint8_t *const *b1 = *(uint8_t *const *const *)(m + 0xe0);
  uint8_t *const *e1 = *(uint8_t *const *const *)(m + 0xe8);
  void *ent = sj_srv_search_entity_vec(b1, e1, guid);
  if (ent)
    return ent;
  {
    uint8_t *const *b2 = *(uint8_t *const *const *)(m + 0x120);
    uint8_t *const *e2 = *(uint8_t *const *const *)(m + 0x128);
    return sj_srv_search_entity_vec(b2, e2, guid);
  }
}

static int sj_srv_install_opt6_get_entity(void)
{
  static const uint8_t sig_getent[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83,
    0xec, 0x20, 0x8b, 0xfa, 0x48, 0x8b, 0xf1, 0x4c
  };
  uintptr_t orig = 0;
  int ok = sj_srv_install_detour(g_srv_rvas->core.entmgr_get_by_guid, sig_getent, sizeof(sig_getent), 10,
                                 (uintptr_t)sj_srv_get_entity_by_guid, &orig,
                                 "cEntityManager::GetEntityByGUID");
  if (ok)
    g_srv_opt6_getent_hooked = 1;
  return ok;
}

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
  if (count > 4u) {
    const uint32_t *end = tags + count;
    any = _mm_or_si128(any, fl_matching_tags4(end - 4, h));
    if (count > 8u) {
      any = _mm_or_si128(any, fl_matching_tags4(tags + 4, h));
      any = _mm_or_si128(any, fl_matching_tags4(end - 8, h));
      if (count > 16u) {
        any = _mm_or_si128(any, fl_matching_tags4(tags + 8, h));
        any = _mm_or_si128(any, fl_matching_tags4(tags + 12, h));
        any = _mm_or_si128(any, fl_matching_tags4(end - 12, h));
        any = _mm_or_si128(any, fl_matching_tags4(end - 16, h));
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
static int fl_match_general(const uint32_t *etags, uint32_t ecnt,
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

/* The plain query and one required tag (plus optional INLIMBO) are very
 * common. Avoid preparing the general filter's stack on this path. */
SJ_SRV_API inline __attribute__((always_inline)) int sj_srv_find_ent_match_tags_sse2(
    const uint32_t *etags,uint32_t ecnt,const uint32_t *must,uint32_t n_must,
    const uint32_t *cant,uint32_t n_cant,const uint32_t *oneof,uint32_t n_oneof) {
  if (!n_oneof && (n_must|n_cant)<=1u && fl_tag_index && ecnt<=32u)
    return (!n_must || fl_has_short_tag(etags,ecnt,*must)) &&
           (!n_cant || !fl_has_short_tag(etags,ecnt,*cant));
  return fl_match_general(etags,ecnt,must,n_must,cant,n_cant,oneof,n_oneof);
}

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

SJ_SRV_API void sj_srv_find_ent_radix_sort(SjSrvFindEntItem *items, size_t n)
{
  _Alignas(16) uint32_t cnt[4][256];
  /* Sorting is a leaf operation: no Lua or host callbacks while borrowed.
     Keep this separate from query results, which survive Lua allocation. */
  static _Thread_local SjSrvFindEntItem radix_tmp[2048];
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

  if(n>=1024u && fl_radix27(items,tmp,n)) {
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

/* =========================================================================
** Opt 26 (Opt 74D-2): 64-Bit Tag Bloom Filter + 64-Slot 32B Packed Per-Cell
**                     SoA Snapshot Cache for FindEntities v5
** ========================================================================= */
#define SJ_SRV_FE_CELL_SNAP_SLOTS   64u
#define SJ_SRV_FE_CELL_SNAP_MASK    (SJ_SRV_FE_CELL_SNAP_SLOTS - 1u)
#define SJ_SRV_FE_CELL_SNAP_MAX_ENT 2048u

typedef struct SjSrvFePackedEnt {
  float          x, y, z;
  uint32_t       guid;
  uint64_t       bloom64;
  const uint8_t *ent;
} SjSrvFePackedEnt;

typedef struct SjSrvFeCellSnapSlot {
  const SjMsvcSpatialCell *cell;
  void *const             *cell_begin;
  void *const             *cell_end;
  uint64_t                 epoch;
  uint32_t                 pos_epoch;
  uint32_t                 count;
  uint32_t                 cap;
  SjSrvFePackedEnt        *items;
} SjSrvFeCellSnapSlot;

FL_GLOBAL SjSrvFeCellSnapSlot g_srv_fe_cell_snaps[SJ_SRV_FE_CELL_SNAP_SLOTS];
/* Positions are invalidated by the existing movement epochs. Verify the
 * actual ordered members too, including replacements with unchanged size. */
FL_GLOBAL const void *fl_snap_members[SJ_SRV_FE_CELL_SNAP_SLOTS][SJ_SRV_FE_CELL_SNAP_MAX_ENT];

/* Opt 29 (Opt 75B-1): Monotonic tag-bloom & 256-bucket per-cell position epochs */
SJ_SRV_API uint32_t sj_srv_fe_pos_bucket(int32_t cx, int32_t cz)
{
  return (((uint32_t)cx * 73856093u) ^ ((uint32_t)cz * 19349663u)) & 255u;
}

SJ_SRV_API uint64_t sj_srv_fe_get_added_bloom(void)
{
  return g_srv_fe_added_bloom;
}

SJ_SRV_API uint64_t sj_srv_fe_get_cell_epoch(void)
{
  return g_srv_fe_cell_epoch;
}

SJ_SRV_API uint32_t sj_srv_fe_get_pos_epoch(int32_t cx, int32_t cz)
{
  return g_srv_fe_pos_epoch[sj_srv_fe_pos_bucket(cx, cz)];
}

SJ_SRV_API void sj_srv_fe_cell_snap_invalidate(void)
{
  uint32_t i;
  g_srv_fe_cell_epoch++;
  g_srv_fe_added_bloom = 0ULL;
  for (i = 0u; i < SJ_SRV_FE_CELL_SNAP_SLOTS; i++) {
    g_srv_fe_cell_snaps[i].cell       = NULL;
    g_srv_fe_cell_snaps[i].cell_begin = NULL;
    g_srv_fe_cell_snaps[i].cell_end   = NULL;
    g_srv_fe_cell_snaps[i].epoch      = 0ULL;
    g_srv_fe_cell_snaps[i].pos_epoch  = 0u;
    g_srv_fe_cell_snaps[i].count      = 0u;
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
  if (fl_tag_index) fl_add_versions[fl_presence_slot(tag_hash)]=++fl_add_clock;
  g_srv_fe_added_bloom |= sj_srv_fe_tag_bloom_hash(tag_hash);
  if (__builtin_popcountll(g_srv_fe_added_bloom) >= 8) {
    /* A bloom rollover only drops snapshot-specific bits. The membership
     * proof still checks every queried add-version and the full live vector.
     * All real cell invalidations still advance the presence generation. */
    if(fl_groups_enabled && fl_tag_index)++fl_tag_rollovers;
    g_srv_fe_cell_epoch++;
    g_srv_fe_added_bloom = 0ULL;
  }
}

SJ_SRV_API void sj_srv_fe_on_remove_tag(void)
{
  /* Monotonic bloom invariant (Opt 75B-1): bloom64 remains a conservative
     superset of live tags; exact etags check guarantees 0 FP and 0 FN. */
}

/* The destination is usable only within one uninterrupted position update.
 * Packed floor uses the same binary32 divisions as the scalar hash. Reject
 * NaNs, infinity and out-of-range cells before conversion to an integer. */
typedef struct FlGridPoint { int32_t x,z; } FlGridPoint;
FL_GLOBAL uint64_t fl_motion_joined,fl_motion_reused;
static inline FlGridPoint fl_note_move(float ox,float oz,float nx,float nz,float cell_sz)
{
  if (cell_sz>0.f && isfinite(cell_sz)) {
    __m128 f=_mm_div_ps(_mm_setr_ps(ox,oz,nx,nz),_mm_set1_ps(cell_sz));
    __m128 ab=_mm_andnot_ps(_mm_set1_ps(-0.0f),f);
    if (_mm_movemask_ps(_mm_cmplt_ps(ab,_mm_set1_ps(2147483648.f)))==15) {
      __m128i tt=_mm_cvttps_epi32(f);
      __m128i ij=_mm_add_epi32(tt,_mm_castps_si128(_mm_cmplt_ps(f,_mm_cvtepi32_ps(tt))));
      int32_t c[4];
      _mm_storeu_si128((__m128i *)(void *)c,ij);
      g_srv_fe_pos_epoch[sj_srv_fe_pos_bucket(c[0],c[1])]++;
      if (c[0]!=c[2] || c[1]!=c[3])
        g_srv_fe_pos_epoch[sj_srv_fe_pos_bucket(c[2],c[3])]++;
      return (FlGridPoint){c[2],c[3]};
    }
  }
  ++g_srv_fe_cell_epoch;
  g_srv_fe_added_bloom=0ULL;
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

#include "client_order.inc"
#include "tag_index.inc"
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

  if (!cells_beg || cells_beg >= cells_end || !(cell_sz > 0.0f) || !(r >= 0.0f))
    return 0u;

  f_x0 = (qx - r) / cell_sz;
  f_z0 = (qz - r) / cell_sz;
  f_x1 = (qx + r) / cell_sz;
  f_z1 = (qz + r) / cell_sz;
  min_cx = (int32_t)f_x0; if ((float)min_cx > f_x0) min_cx--;
  min_cz = (int32_t)f_z0; if ((float)min_cz > f_z0) min_cz--;
  max_cx = (int32_t)f_x1; if ((float)max_cx > f_x1) max_cx--;
  max_cz = (int32_t)f_z1; if ((float)max_cz > f_z1) max_cz--;

  if (min_cx > max_cx || min_cz > max_cz)
    return 0u;

  r2 = r * r;
  check_circle = (cell_sz <= 2.0f * r) ? 1 : 0;
  if (use_snap) {
    if (g_srv_fe_last_cell_sz != cell_sz) {
      g_srv_fe_last_cell_sz = cell_sz;
      g_srv_fe_cell_epoch++;
      g_srv_fe_added_bloom = 0ULL;
    }
    if (n_must > 0u)  must_mask  = sj_srv_fe_tags_bloom_mask(must, n_must);
    if (n_oneof > 0u) oneof_mask = sj_srv_fe_tags_bloom_mask(oneof, n_oneof);
    if (n_cant > 0u)  cant_mask  = sj_srv_fe_tags_bloom_mask(cant, n_cant);
  }

  for (cx = min_cx; cx <= max_cx; cx++) {
    const SjMsvcSpatialCell *cell = sj_srv_spatial_lower_bound(cur_beg, cells_end, cx, min_cz);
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
          /* Iterate the live vector in its original order after conservative
           * group filtering. Every surviving member still gets an exact check. */
          if(fl_groups_enabled && (n_must || (n_oneof && n_oneof<=4u))){
            FlFilterBits plan;
            const uint64_t (*groups)[FL_TAG_STRIDE]=
                fl_group_filter(cell,cnt_sz,must,n_must,oneof,n_oneof,&plan);
            if(groups){
              size_t looked=0;
              for(unsigned g=0;g<(cnt_sz+63u)/64u;g++){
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
                  if(!sj_srv_find_ent_match_tags_sse2(ets->data,ets->count,must,n_must,cant,n_cant,oneof,n_oneof))continue;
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
        }
        if (cnt_sz >= 8u && cnt_sz <= SJ_SRV_FE_CELL_SNAP_MAX_ENT) {
          uint32_t cnt = (uint32_t)cnt_sz;
          uint32_t pbucket = sj_srv_fe_pos_bucket(cell->cx, cell->cz);
          uint32_t cur_pepoch = g_srv_fe_pos_epoch[pbucket];
          uintptr_t cu = (uintptr_t)cell;
          unsigned si=(unsigned)(((cu >> 5) ^ (cu >> 11)) & SJ_SRV_FE_CELL_SNAP_MASK);
          SjSrvFeCellSnapSlot *sl = &g_srv_fe_cell_snaps[si];
          if (sl->cell == cell && sl->cell_begin == ebeg && sl->cell_end == eend &&
              sl->epoch == g_srv_fe_cell_epoch && sl->count == cnt && sl->items &&
              (fl_tag_index ? fl_same_members(fl_snap_members[si],ebeg,cnt) :
                               sl->pos_epoch == cur_pepoch)) {
            if(sl->pos_epoch!=cur_pepoch)
              fl_refresh_xyz(sl,ebeg,cnt,cur_pepoch);
            const SjSrvFePackedEnt *pitems = sl->items;
            uint64_t added_b = g_srv_fe_added_bloom;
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
                  uint32_t n_cant_eff = ((eff_bloom & cant_mask) == 0ULL) ? 0u : n_cant;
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
          if (cnt > sl->cap) {
            uint32_t ncap = (cnt + 31u) & ~31u;
            SjSrvFePackedEnt *ni = (SjSrvFePackedEnt *)realloc(
                sl->items, (size_t)ncap * sizeof(SjSrvFePackedEnt));
            if (ni) {
              sl->items = ni;
              sl->cap = ncap;
            }
          }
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
            sl->cell = cell;
            sl->cell_begin = ebeg;
            sl->cell_end = eend;
            sl->epoch = g_srv_fe_cell_epoch;
            if (fl_tag_index) memcpy(fl_snap_members[si],ebeg,cnt*sizeof(void *));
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
  }
  return total;
}

static void sj_srv_spatial_query_impl(void *sh, const float *center2,
                                      float radius, void *ctx,
                                      srv_spatial_vis_fn visitor)
{
  const uint8_t *s = (const uint8_t *)sh;
  float cell_sz = *(const float *)(s + 0x38);
  float cx0 = center2[0], cz0 = center2[1];
  int32_t min_cx = (int32_t)floorf((cx0 - radius) / cell_sz);
  int32_t min_cz = (int32_t)floorf((cz0 - radius) / cell_sz);
  int32_t max_cx = (int32_t)floorf((cx0 + radius) / cell_sz);
  int32_t max_cz = (int32_t)floorf((cz0 + radius) / cell_sz);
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

      if (!skip_circle_test) {
        float x0 = (float)ix * cell_sz;
        float z0 = (float)iz * cell_sz;
        if (!g_srv_cell_circle_fn(sh, center2, radius, x0, z0, x0 + cell_sz, z0 + cell_sz))
          continue;
      }

      cbegin = *(const SjMsvcSpatialCell *const *)(s + 0x08);
      cend   = *(const SjMsvcSpatialCell *const *)(s + 0x10);
      cell = sj_srv_sh_cell_ht64_find(&g_srv_sh_cell_ht64, sh, cbegin, cend, ix, iz);
      if (!cell)
        continue;

      /* Zero-copy direct iteration over cell->ents + Opt 8 v4 inline SSE2 tag matcher
         (eliminates per-cell std::vector copy AND per-entity visitor/HasTag calls). */
      if (use_sse2_vis) {
        void **it  = cell->ents.begin;
        void **end = cell->ents.end;
        for (; it != end; it++) {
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
          if (d2 > r2)
            continue;
          ets = (const SjMsvcTagSet *)(ent + 0x150);
          if (!sj_srv_find_ent_match_tags_sse2(ets->data, ets->count,
                                               must_d, must_n,
                                               cant_d, cant_n,
                                               oneof_d, oneof_n))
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

/* Opt 8: SimProxy::FindEntities fast path (eliminates Klei's dead 2nd query
   0x1159c0 + uses the active VM table layout for O(N) C-side table build). */
typedef struct SjHashedStr {
  uint32_t hash;
  uint32_t pad;
  void    *str_ptr;
} SjHashedStr;

typedef void    (*srv_tagset_ctor_fn)(SjMsvcTagSet *ts);
typedef void    (*srv_tagset_dtor_fn)(SjMsvcTagSet *ts);
typedef uint8_t (*srv_tagset_has_fn)(const SjMsvcTagSet *ts, const SjHashedStr *hs);
typedef void    (*srv_tagset_add_fn)(SjMsvcTagSet *ts, const SjHashedStr *hs);
typedef void    (*srv_parse_tags_fn)(lua_State *L, SjMsvcTagSet *ts);
typedef void    (*srv_vec_reserve_fn)(SjMsvcPtrVec *vec, size_t cap);
typedef void    (*srv_klei_free_fn)(void *ptr);
typedef void    (*srv_entmgr_find_fn)(void *em, const float *pos, float radius,
                                      const SjMsvcTagSet *must,
                                      const SjMsvcTagSet *cant,
                                      const SjMsvcTagSet *oneof,
                                      SjMsvcPtrVec *out_vec);

FL_GLOBAL srv_tagset_ctor_fn g_srv_tagset_ctor FL_INIT(NULL);
FL_GLOBAL srv_tagset_dtor_fn g_srv_tagset_dtor FL_INIT(NULL);
FL_GLOBAL srv_tagset_has_fn  g_srv_tagset_has FL_INIT(NULL);
FL_GLOBAL srv_tagset_add_fn  g_srv_tagset_add FL_INIT(NULL);
FL_GLOBAL srv_parse_tags_fn  g_srv_parse_tags FL_INIT(NULL);
FL_GLOBAL srv_vec_reserve_fn g_srv_vec_reserve FL_INIT(NULL);
FL_GLOBAL srv_klei_free_fn   g_srv_klei_free FL_INIT(NULL);
FL_GLOBAL srv_entmgr_find_fn g_srv_entmgr_find FL_INIT(NULL);

/* Keep only registry indices. Resolve against the calling thread's globals
   on every access, including after a mod replaces Ents or its metatable. */
FL_GLOBAL global_State *g_srv_lua_cache_g FL_INIT(NULL);
FL_GLOBAL int g_srv_ents_key_ref FL_INIT(LUA_NOREF);
FL_GLOBAL int g_srv_entity_lo_ref FL_INIT(LUA_NOREF); /* net_entity:set(inst) */
FL_GLOBAL int g_srv_entity_hi_ref FL_INIT(LUA_NOREF); /* Sim:CreateEntity */
FL_GLOBAL int g_srv_ent_mt_ref FL_INIT(LUA_NOREF);
FL_GLOBAL int g_srv_spawn_prefab_ok FL_INIT(0);

/* Opt 8 v5 + Opt 26 + Opt 27: Fast Lua tag-table extractor (zero Lua C-API).
   Returns >= 0 tag count if parsed directly (metatable-free pure-string array
   or nil), or -1 to fall back cleanly to stock ParseTagTable. */
static int sj_srv_fe_parse_tag_tv(const TValue *tv, uint32_t *out, int max_n)
{
  const GCtab *t;
  uint32_t asz, i;
  int cnt = 0;

  if (tvisnil(tv))
    return 0;
  if (!tvistab(tv))
    return -1;
  t = tabV(tv);
  if (tabref(t->metatable) != NULL || t->hmask > 0u)
    return -1;
  asz = t->asize;
  for (i = 1u; i < asz; i++) {
    cTValue *v = arrayslot(t, i);
    if (tvisnil(v)) {
      while(++i<asz) if (!tvisnil(arrayslot(t,i))) return -1;
      break;
    }
    if (!tvisstr(v) || cnt >= max_n || !fl_checked_tag(strV(v),out+cnt))
      return -1;
    ++cnt;
  }
  return cnt;
}

/* Read the live Ents table only after result allocation. On the ordinary
 * number-mode VM the encoding of every strictly positive uint32 is unique.
 * Preserve the numeric-zero fallback, including -0, and follow collisions. */
static inline void fl_read_guid(const GCtab *et,TValue *out,uint32_t id) {
  if (id<et->asize) {
    out->u64=arrayslot(et,id)->u64;
  } else if(id) {
    TValue key;
    key.n=(lua_Number)id;
    const Node *slot=hashnum(et,&key);
    while(slot && slot->key.u64!=key.u64)slot=nextnode(slot);
    if(slot)out->u64=slot->val.u64;
    else setnilV(out);
  } else {
    cTValue *v=sj_lj_tab_getu32_fast(et,0);
    if(v)out->u64=v->u64;else setnilV(out);
  }
}
static inline void fl_gather_items(const GCtab *et,TValue *arr,const SjSrvFindEntItem *items,size_t n)
{
  size_t i=0;
  const uint32_t asize=et->asize;
  const TValue *values=tvref(et->array);
  /* A dense prefix can be copied in independent groups with a single
   * branch. Use unsigned comparisons for high GUIDs. Fall through at
   * the first group containing a possible hash key. */
  if(asize && n>=8u) {
    for(;i+4u<=n;i+=4u) {
      uint32_t a=items[i].guid,b=items[i+1].guid,c=items[i+2].guid,d=items[i+3].guid;
      if(a>=asize || b>=asize || c>=asize || d>=asize)break;
      arr[i+1].u64=values[a].u64;
      arr[i+2].u64=values[b].u64;
      arr[i+3].u64=values[c].u64;
      arr[i+4].u64=values[d].u64;
    }
  }
  for(;i<n;i++)fl_read_guid(et,arr+i+1,items[i].guid);
}

#include "registered.inc"
FL_GLOBAL int (*fl_stock_find)(void*,lua_State*);
static int sj_srv_sim_find_entities_impl(void *sim_proxy, lua_State *L, int arg_base)
{
  ++fl_find_calls;
  int original_order=0;
  size_t initial_capacity=20u;
  TValue *base = L->base;
  int nargs = (int)(L->top - base) - arg_base;
  void *sim = sim_proxy ? *(void **)sim_proxy : NULL;
  void *em  = sim ? *(void **)((uint8_t *)sim + 0x78) : NULL;

  /* Direct coordinates and tags, conservative cell filtering, ordered
     gather from the live Ents table. Result allocation remains in Lua. */
  if (nargs>=4) {
    for(int arg=0;arg<4;arg++) {
      cTValue *v=base+arg_base+arg;
      if(!tvisnumber(v) || !isfinite(numberVnum(v)) || fabs(numberVnum(v))>1000000. ||
         (arg==3 && numberVnum(v)<0))
        return arg_base?-1:fl_stock_find(sim_proxy,L);
    }
  }
  if (em && nargs >= 4 && nargs <= 7 &&
      tvisnumber(&base[arg_base + 0]) &&
      tvisnumber(&base[arg_base + 1]) &&
      tvisnumber(&base[arg_base + 2]) &&
      tvisnumber(&base[arg_base + 3])) {
    uint32_t must_b[32], cant_b[33], oneof_b[32];
    int n_must = 0, n_cant = 0, n_oneof = 0;
    int parse_ok = 1;
    if (nargs >= 5) {
      n_must = sj_srv_fe_parse_tag_tv(&base[arg_base + 4], must_b, 32);
      if (n_must < 0) parse_ok = 0;
    }
    if (parse_ok && nargs >= 6) {
      n_cant = sj_srv_fe_parse_tag_tv(&base[arg_base + 5], cant_b, 32);
      if (n_cant < 0) parse_ok = 0;
    }
    if (parse_ok && nargs >= 7) {
      n_oneof = sj_srv_fe_parse_tag_tv(&base[arg_base + 6], oneof_b, 32);
      if (n_oneof < 0) parse_ok = 0;
    }
    if (parse_ok) {
      const uint8_t *sh = *(const uint8_t *const *)((const uint8_t *)em + 0x208);
      if (sh) {
        float qx = (float)numberVnum(&base[arg_base + 0]);
        float qy = (float)numberVnum(&base[arg_base + 1]);
        float qz = (float)numberVnum(&base[arg_base + 2]);
        float rad = (float)numberVnum(&base[arg_base + 3]);
        const SjMsvcSpatialCell *cbeg = *(const SjMsvcSpatialCell *const *)(sh + 0x08);
        const SjMsvcSpatialCell *cend = *(const SjMsvcSpatialCell *const *)(sh + 0x10);
        float cell_sz = *(const float *)(sh + 0x38);
        int has_cls = 0, k;
        for (k = 0; k < n_must; k++)  if (must_b[k]  == 0x321a0c13u) { has_cls = 1; break; }
        for (k = 0; !has_cls && k < n_oneof; k++) if (oneof_b[k] == 0x321a0c13u) { has_cls = 1; break; }
        if (!has_cls)
          cant_b[n_cant++] = 0x321a0c13u;

        {
          uint32_t shape=fl_query_shape(qx,qy,qz,rad,must_b,n_must,cant_b,n_cant,oneof_b,n_oneof);
          if (fl_prefer_engine(shape,&initial_capacity)) {
            original_order=1;
            ++fl_order_native;
            goto engine_scan;
          }
          SjSrvFindEntItem stack_items[SJ_SRV_FE_CELL_SNAP_MAX_ENT];
          SjSrvFindEntItem *items = stack_items;
          size_t cap = sizeof(stack_items) / sizeof(stack_items[0]);
          size_t n = sj_srv_fe_scan_cells_raw(cbeg, cend, cell_sz, qx, qy, qz, rad,
                                              n_must  ? must_b  : NULL, (uint32_t)n_must,
                                              n_cant  ? cant_b  : NULL, (uint32_t)n_cant,
                                              n_oneof ? oneof_b : NULL, (uint32_t)n_oneof,
                                              items, cap);
          if (n > cap) {
            items = (SjSrvFindEntItem *)malloc(n * sizeof(SjSrvFindEntItem));
            if (items) {
              cap = n;
              n = sj_srv_fe_scan_cells_raw(cbeg, cend, cell_sz, qx, qy, qz, rad,
                                           n_must  ? must_b  : NULL, (uint32_t)n_must,
                                           n_cant  ? cant_b  : NULL, (uint32_t)n_cant,
                                           n_oneof ? oneof_b : NULL, (uint32_t)n_oneof,
                                           items, cap);
              if (n > cap) {
                free(items);
                goto engine_scan;
              }
            } else {
              goto engine_scan;
            }
          }

          if (n > 1u) {
            sj_srv_find_ent_radix_sort(items, n);
            if (fl_needs_game_order(items,n)) {
              fl_note_ambiguity(shape,n);
              initial_capacity=fl_order_capacity(n);
              if (items != stack_items) free(items);
              original_order=1;
              ++fl_order_native;
              goto engine_scan;
            }
          }

          {
            fl_note_clear_order(shape);
            global_State *g = G(L);
            const GCtab *et;
            int built = 0;
            if (n == 0u) {
              lua_createtable(L, 0, 0);
              built = 1;
            } else if (g_srv_lua_cache_g == g && n <= 65536u &&
                       (et = sj_current_plain_ents(L, g_srv_ents_key_ref)) != NULL) {
              sj_guid_new_result(L, et, (int)n);
              {
                GCtab *out_t = tabV(L->top - 1);
                if (out_t && out_t->asize > (uint32_t)n && !fl_requires_barrier(G(L), obj2gco(out_t))) {
                  TValue *arr = tvref(out_t->array);
                  fl_gather_items(et,arr,items,n);
                  built = 1;
                } else {
                  lua_pop(L, 1);
                }
              }
            }
            if (!built) {
              int ents_idx;
              size_t i;
              lua_getfield(L, LUA_GLOBALSINDEX, "Ents");
              ents_idx = lua_gettop(L);
              lua_createtable(L, (int)n, 0);
              for (i = 0u; i < n; i++) {
                lua_rawgeti(L, ents_idx, (int)items[i].guid);
                lua_rawseti(L, -2, (int)(i + 1u));
              }
              lua_remove(L, ents_idx);
            }
          }
          if (items != stack_items)
            free(items);
          if (arg_base != 0) {
            /* Zero-stack-shift return for Luna<SimProxy>::thunk! */
            TValue *res_tv = L->top - 1;
            L->base[0].u64 = res_tv->u64;
            L->top = L->base + 1;
          }
          return 1;
        }
      }
    }
  }

engine_scan:
  /* Arguments already validated on the tie path include the Lua self value.
     Unsupported arguments still enter through the normal shifted thunk. */
  if (arg_base != 0 && !original_order)
    return -1;

  {
    SjMsvcTagSet must_ts, cant_ts, oneof_ts;
    SjMsvcPtrVec results;
    float pos[3];
    float radius;
    SjHashedStr inlimbo_hs;

    g_srv_tagset_ctor(&must_ts);
    g_srv_tagset_ctor(&cant_ts);
    g_srv_tagset_ctor(&oneof_ts);

    pos[2] = (float)luaL_checknumber(L, arg_base+3);
    pos[1] = (float)luaL_checknumber(L, arg_base+2);
    pos[0] = (float)luaL_checknumber(L, arg_base+1);
    radius = (float)luaL_checknumber(L, arg_base+4);

    if (nargs >= 5) {
      lua_pushvalue(L, arg_base+5);
      g_srv_parse_tags(L, &must_ts);
    }
    if (nargs >= 6) {
      lua_pushvalue(L, arg_base+6);
      g_srv_parse_tags(L, &cant_ts);
    }
    if (nargs >= 7) {
      lua_pushvalue(L, arg_base+7);
      g_srv_parse_tags(L, &oneof_ts);
    }

    inlimbo_hs.hash = 0x321a0c13U;
    inlimbo_hs.pad = 0;
    inlimbo_hs.str_ptr = NULL;
    if (!g_srv_tagset_has(&must_ts, &inlimbo_hs) &&
        !g_srv_tagset_has(&oneof_ts, &inlimbo_hs)) {
      g_srv_tagset_add(&cant_ts, &inlimbo_hs);
    }

    memset(&results, 0, sizeof(results));
    g_srv_vec_reserve(&results,initial_capacity);

    g_srv_entmgr_find(em, pos, radius,
                      must_ts.count  > 0 ? &must_ts  : NULL,
                      cant_ts.count  > 0 ? &cant_ts  : NULL,
                      oneof_ts.count > 0 ? &oneof_ts : NULL,
                      &results);

    {
      size_t n = (results.end > results.begin) ? (size_t)(results.end - results.begin) : 0;
      uint32_t local_ids[256];
      uint32_t *ids=local_ids;
      if (!n) {lua_createtable(L,0,0); goto cleanup_fallback;}
      if (n>256 && (n>65536 || !(ids=(uint32_t*)malloc(n*sizeof(*ids))))) {
        if(results.begin) g_srv_klei_free(results.begin);
        g_srv_tagset_dtor(&oneof_ts);
        g_srv_tagset_dtor(&cant_ts);
        g_srv_tagset_dtor(&must_ts);
        return arg_base ? -1 : fl_stock_find(sim_proxy,L);
      }
      for(size_t i=0;i<n;i++) {
        const uint8_t *ent=(const uint8_t*)results.begin[i];
        if(i+8u<n) __builtin_prefetch(results.begin[i+8u],0,1);
        ids[i]=*(const uint32_t*)(ent+8);
      }
      lua_getfield(L,LUA_GLOBALSINDEX,"Ents");
      int idx=lua_gettop(L);
      lua_createtable(L,(int)n,0);
      GCtab *out_t=tabV(L->top-1);
      if(tvistab(L->top-2) && !tabref(tabV(L->top-2)->metatable) &&
         out_t->asize>n && !fl_requires_barrier(G(L),obj2gco(out_t))) {
        const GCtab *et=tabV(L->top-2);
        TValue *arr=tvref(out_t->array);
        /* The host has already chosen the exact order, including ties. */
        for(size_t i=0;i<n;i++)fl_read_guid(et,arr+i+1,ids[i]);
      } else {
        for(size_t i=0;i<n;i++) {
          lua_rawgeti(L,idx,(int)ids[i]);
          lua_rawseti(L,-2,(int)(i+1));
        }
      }
      if(ids!=local_ids) free(ids);
      lua_remove(L,idx);
    }

cleanup_fallback:
    if (results.begin)
      g_srv_klei_free(results.begin);
    g_srv_tagset_dtor(&oneof_ts);
    g_srv_tagset_dtor(&cant_ts);
    g_srv_tagset_dtor(&must_ts);
    if (arg_base) {
      L->base[0].u64=L->top[-1].u64;
      L->top=L->base+1;
    }
    return 1;
  }
}

static int sj_srv_sim_find_entities_fast(void *sim_proxy, lua_State *L)
{
  FL_ROUTE(2,sim_proxy,L,0);
  if (!fl_vm_ok(L)) return fl_stock_find(sim_proxy,L);
  return sj_srv_sim_find_entities_impl(sim_proxy, L, 0);
}

/* Build 768513 has several QueryCircle template instantiations with the
 * same prologue. Only the FindEntities visitors use our tag/position context.
 * The client screen-picking version at 0x122040 calls a different visitor. */
static int sj_srv_query_visitor_matches(uintptr_t query, uintptr_t visitor)
{
  const uintptr_t call = query + 0x239;
  const uint8_t *p = (const uint8_t *)(g_srv_base + call);
  int32_t offset;
  memcpy(&offset, p + 1, sizeof(offset));
  if (p[0] == 0xe8 && call + 5 + offset == visitor) return 1;
  if (g_srv_log) g_srv_log("SrvOpt skip spatial query 0x%llx: unexpected visitor",
                           (unsigned long long)query);
  return 0;
}

static int sj_srv_install_opt7_8_spatial(int *out_sh, int *out_fe)
{
  static const uint8_t sig_sh[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x50, 0x10, 0x53,
    0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41
  };
  static const uint8_t sig_cc[8]    = {0x48, 0x83, 0xec, 0x38, 0xf3, 0x0f, 0x10, 0x22};
  static const uint8_t sig_vis[8]   = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74};
  static const uint8_t sig_fe[16]   = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18, 0x48
  };
  static const uint8_t sig_tctor[8] = {0x33, 0xc0, 0x48, 0x89, 0x49, 0x30, 0x89, 0x41};
  static const uint8_t sig_tdtor[5] = {0x48, 0x8b, 0x49, 0x38, 0xe9};
  static const uint8_t sig_thas[8]  = {0x8b, 0x41, 0x40, 0x85, 0xc0, 0x74, 0x5a, 0x4c};
  static const uint8_t sig_tadd_srv[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c};
  static const uint8_t sig_tadd_cli[8] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c};
  const uint8_t *sig_tadd = g_srv_rvas->is_client ? sig_tadd_cli : sig_tadd_srv;
  static const uint8_t sig_parse[8] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x56, 0x48, 0x83};
  static const uint8_t sig_emfe[8]  = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48};
  static const uint8_t sig_resv[8]  = {0x41, 0x54, 0x48, 0x83, 0xec, 0x40, 0x48, 0xc7};
  static const uint8_t sig_vinsn[8] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x56, 0x57, 0x41};
  static const uint8_t sig_free[6]  = {0x48, 0x8b, 0xd1, 0x33, 0xc9, 0xe9};
  int sh_ok = 0, fe_ok = 0;
  int tdtor_ok = 0;

  /* Opt 7: SpatialHash::QueryCircle (both cached & raw visitors) */
  if (sj_srv_query_visitor_matches(g_srv_rvas->spatial.query_cached, g_srv_rvas->spatial.vis_cached) &&
      sj_srv_query_visitor_matches(g_srv_rvas->spatial.query_raw, g_srv_rvas->spatial.vis_raw) &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.cell_circle, sig_cc, sizeof(sig_cc), "Spatial::CellCircle") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.vis_cached, sig_vis, sizeof(sig_vis), "Spatial::VisCached") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.vis_raw, sig_vis, sizeof(sig_vis), "Spatial::VisRaw")) {
    uintptr_t o1 = 0, o2 = 0;
    g_srv_cell_circle_fn     = (srv_cell_circle_fn)(g_srv_base + g_srv_rvas->spatial.cell_circle);
    g_srv_spatial_vis_cached = (srv_spatial_vis_fn)(g_srv_base + g_srv_rvas->spatial.vis_cached);
    g_srv_spatial_vis_raw    = (srv_spatial_vis_fn)(g_srv_base + g_srv_rvas->spatial.vis_raw);
    if (sj_srv_verify_bytes(g_srv_rvas->spatial.vec_insert_n, sig_vinsn, sizeof(sig_vinsn), "Spatial::VecInsertN"))
      g_srv_vec_insert_n = (srv_vec_insert_n_fn)(g_srv_base + g_srv_rvas->spatial.vec_insert_n);
    int q1 = sj_srv_install_detour(g_srv_rvas->spatial.query_cached, sig_sh, sizeof(sig_sh), 11,
                                   (uintptr_t)sj_srv_spatial_query_cached, &o1,
                                   "SpatialHash::QueryCached");
    int q2 = sj_srv_install_detour(g_srv_rvas->spatial.query_raw, sig_sh, sizeof(sig_sh), 11,
                                   (uintptr_t)sj_srv_spatial_query_raw, &o2,
                                   "SpatialHash::QueryRaw");
    sh_ok = (q1 && q2);
  }

  /* Opt 8: SimProxy::FindEntities fast path */
  if (sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_dtor, sig_tdtor, sizeof(sig_tdtor), "cTagSet::dtor")) {
    int32_t jmp_rel = 0;
    uintptr_t jmp_tgt;
    memcpy(&jmp_rel, (const uint8_t *)(g_srv_base + g_srv_rvas->spatial.tagset_dtor) + 5, 4);
    jmp_tgt = (uintptr_t)((intptr_t)(g_srv_rvas->spatial.tagset_dtor + 9) + (intptr_t)jmp_rel);
    if (jmp_tgt == g_srv_rvas->spatial.klei_free) {
      tdtor_ok = 1;
    } else if (g_srv_log) {
      g_srv_log("SrvOpt skip cTagSet::dtor: jmp target mismatch (got 0x%llx exp 0x%llx)",
                (unsigned long long)jmp_tgt, (unsigned long long)g_srv_rvas->spatial.klei_free);
    }
  }
  if (sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_ctor, sig_tctor, sizeof(sig_tctor), "cTagSet::ctor") &&
      tdtor_ok &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_has_tag, sig_thas, sizeof(sig_thas), "cTagSet::HasTag") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_add_tag, sig_tadd, 8, "cTagSet::AddTag") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.parse_tag_table, sig_parse, sizeof(sig_parse), "ParseTagTable") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.em_find_entities, sig_emfe, sizeof(sig_emfe), "EntMgr::FindEnts") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.vec_reserve, sig_resv, sizeof(sig_resv), "VecReserve") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.klei_free, sig_free, sizeof(sig_free), "KleiFree")) {
    uintptr_t o_fe = 0;
    g_srv_tagset_ctor = (srv_tagset_ctor_fn)(g_srv_base + g_srv_rvas->spatial.tagset_ctor);
    g_srv_tagset_dtor = (srv_tagset_dtor_fn)(g_srv_base + g_srv_rvas->spatial.tagset_dtor);
    g_srv_tagset_has  = (srv_tagset_has_fn)(g_srv_base + g_srv_rvas->spatial.tagset_has_tag);
    g_srv_tagset_add  = (srv_tagset_add_fn)(g_srv_base + g_srv_rvas->spatial.tagset_add_tag);
    g_srv_parse_tags  = (srv_parse_tags_fn)(g_srv_base + g_srv_rvas->spatial.parse_tag_table);
    g_srv_entmgr_find = (srv_entmgr_find_fn)(g_srv_base + g_srv_rvas->spatial.em_find_entities);
    g_srv_vec_reserve = (srv_vec_reserve_fn)(g_srv_base + g_srv_rvas->spatial.vec_reserve);
    g_srv_klei_free   = (srv_klei_free_fn)(g_srv_base + g_srv_rvas->spatial.klei_free);
    fe_ok = sj_srv_install_detour(g_srv_rvas->spatial.sim_find_entities, sig_fe, sizeof(sig_fe), 11,
                                  (uintptr_t)sj_srv_sim_find_entities_fast, &o_fe,
                                  "SimProxy::FindEntities");
    fl_stock_find=(int(*)(void*,lua_State*))o_fe;
  }

  *out_sh = sh_ok;
  *out_fe = fe_ok;
  return (sh_ok || fe_ok);
}

/* =========================================================================
** Opt 9 v3: Zero-Lua-API Luna<T>::thunk Cached-MT-Node* Dispatch (33 Server
**           Proxy & net_* Classes, Coroutine/ABA-Safe + Zero-Stack-Shift
**           Entity & net_entity Inline Fast Paths)
** ========================================================================= */

#define SJ_SRV_LUNA_NCLASSES 33

static inline uint8_t *sj_srv_ent_resolve(void *proxy);

/* StarveJIT 1.2.4 (MIT), STARVEJIT-2R. The tick can remain unchanged
   while PostUpdate retires an entity or its slot is reused. Check the
   identity only when retiring, including calls declined by FastMethods. */
static inline uint8_t *fl_retire_target(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) {
    uint32_t guid = *(const uint32_t *)(ent + 0x08);
    if (guid == UINT32_MAX || guid != *(const uint32_t *)((const uint8_t *)proxy + 0x10)) {
      return NULL;
    }
  }
  return ent;
}

static inline int fl_retire_fallback(lua_State *L, void *obj, lua_CFunction original)
{
  if (!fl_retire_target(obj)) {
    L->top = L->base;
    return 0;
  }
  /* Keep self and all arguments rooted. DST owns the call and its result. */
  return original(L);
}

static inline void     sj_srv_nv_mark_dirty(void *nv);

SJ_SRV_API int sj_srv_luna_cached_mt_valid(const void *reg_tab,
                                           const void *cached_reg_tab,
                                           uint32_t reg_hmask,
                                           uint32_t cached_reg_hmask,
                                           const void *cached_node,
                                           const void *node_key_str,
                                           const void *cn_str,
                                           int node_val_istab,
                                           const void *node_val_tab,
                                           const void *mt)
{
  if (!reg_tab || reg_tab != cached_reg_tab)
    return 0;
  if (reg_hmask != cached_reg_hmask)
    return 0;
  if (!cached_node || !cn_str || node_key_str != cn_str)
    return 0;
  if (!node_val_istab || !mt || node_val_tab != mt)
    return 0;
  return 1;
}

typedef struct SjSrvLunaSlot {
  const char    *class_name;
  uintptr_t      thunk_rva;
  uintptr_t      tag_rva;
  lua_CFunction  orig_thunk;
  global_State  *cached_g;
  const GCtab   *cached_reg_tab;
  uint32_t       cached_reg_hmask;
  const Node    *cached_mt_node;
  const GCstr   *cached_cn_str;
  const GCtab   *cached_mt;
} SjSrvLunaSlot;

FL_GLOBAL SjSrvLunaSlot g_srv_luna[SJ_SRV_LUNA_NCLASSES];

typedef struct SjSrvLunaFastRegs {
  uintptr_t ent_is_valid;
  uintptr_t ent_has_tag;
  uintptr_t ent_has_any_tag;
  uintptr_t ent_has_all_tags;
  uintptr_t ent_get_parent;
  uintptr_t ent_get_platform;
  uintptr_t ent_retire;
  uintptr_t phys_set_cmask;
  uintptr_t anim_set_addcol;
  uintptr_t anim_set_multcol;
  uintptr_t anim_ovr_multcol;
  uintptr_t sim_create_ent;
  uintptr_t sim_spawn_prefab;
  uintptr_t sim_find_ents;
  uintptr_t sim_register_tags, sim_registered;
  uintptr_t nv_ent_value;
  uintptr_t nv_ent_set;
  uintptr_t nv_ent_set_local;
} SjSrvLunaFastRegs;

FL_GLOBAL SjSrvLunaFastRegs g_srv_luna_fast;

static void sj_srv_init_luna_tables(void)
{
  size_t i;
  const SjWin64EngineRvas *R = g_srv_rvas;
  memset(g_srv_luna, 0, sizeof(g_srv_luna));
  memset(&g_srv_luna_fast, 0, sizeof(g_srv_luna_fast));
  if (!R || !g_srv_base)
    return;
  for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
    g_srv_luna[i].class_name = R->luna[i].class_name;
    g_srv_luna[i].thunk_rva  = R->luna[i].thunk_rva;
    g_srv_luna[i].tag_rva    = R->luna[i].tag_rva;
  }
  g_srv_luna_fast.ent_is_valid     = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "IsValid");
  g_srv_luna_fast.ent_has_tag      = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "HasTag");
  g_srv_luna_fast.ent_has_any_tag  = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "HasAnyTag");
  g_srv_luna_fast.ent_has_all_tags = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "HasAllTags");
  g_srv_luna_fast.ent_get_parent   = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "GetParent");
  g_srv_luna_fast.ent_get_platform = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "GetPlatform");
  g_srv_luna_fast.ent_retire       = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "Retire");
  g_srv_luna_fast.phys_set_cmask   = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_PHYSICS].reg_table_rva, "SetCollisionMask");
  g_srv_luna_fast.anim_set_addcol  = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ANIMSTATE].reg_table_rva, "SetAddColour");
  g_srv_luna_fast.anim_set_multcol = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ANIMSTATE].reg_table_rva, "SetMultColour");
  g_srv_luna_fast.anim_ovr_multcol = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ANIMSTATE].reg_table_rva, "OverrideMultColour");
  g_srv_luna_fast.sim_create_ent   = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "CreateEntity");
  g_srv_luna_fast.sim_spawn_prefab = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "SpawnPrefab");
  g_srv_luna_fast.sim_register_tags = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "RegisterFindTags");
  g_srv_luna_fast.sim_registered    = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "FindEntities_Registered");
  g_srv_luna_fast.sim_find_ents    = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "FindEntities");
  g_srv_luna_fast.nv_ent_value     = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_NV_ENTITY].reg_table_rva, "value");
  g_srv_luna_fast.nv_ent_set       = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_NV_ENTITY].reg_table_rva, "set");
  g_srv_luna_fast.nv_ent_set_local = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_NV_ENTITY].reg_table_rva, "set_local");
}

static void sj_srv_rm3_preser_on_reset(void);
static void sj_srv_pw_ro_reset(void);
static void sj_srv_pw_ro_reset_if_g(global_State *g);

static void sj_srv_purge_lua_caches(void)
{
  int i;
  for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
    g_srv_luna[i].cached_g         = NULL;
    g_srv_luna[i].cached_reg_tab   = NULL;
    g_srv_luna[i].cached_reg_hmask = 0u;
    g_srv_luna[i].cached_mt_node   = NULL;
    g_srv_luna[i].cached_cn_str    = NULL;
    g_srv_luna[i].cached_mt        = NULL;
  }
  g_srv_lua_cache_g   = NULL;
  g_srv_ents_key_ref = LUA_NOREF;
  g_srv_entity_lo_ref = LUA_NOREF;
  g_srv_entity_hi_ref = LUA_NOREF;
  g_srv_ent_mt_ref    = LUA_NOREF;
  sj_srv_pw_ro_reset();
  sj_srv_fe_cell_snap_invalidate();
  sj_srv_rm3_preser_on_reset();
}

/* Opt 9 v4 (R29B Opt 72C): SimProxy::SpawnPrefab nil-tail arg validator +
   zero-stack-shift Luna<SimProxy>::thunk fast path. */
SJ_SRV_API int sj_srv_sim_spawnprefab_args_ok(int nargs, int arg0_is_str,
                                              int tail_all_nil, int sim_state)
{
  if (sim_state == 2)
    return 0; /* Shutting down -> return nil (handled separately). */
  if (nargs < 1 || nargs > 5 || !arg0_is_str)
    return 0;
  if (nargs > 1 && !tail_all_nil)
    return 0;
  return 1;
}

static int sj_srv_sim_rethrow_lua_err(lua_State *L)
{
  return lua_error(L);
}

static int sj_srv_sim_spawn_prefab_luna(void *sim_proxy, lua_State *L)
{
  typedef void *(*em_get_guid_fn)(void *em, uint32_t guid);
  typedef void (*ent_on_spawn_fn)(void *ent);
  typedef void (*nm_ref_fn)(void *nm, void *netcomp);
  typedef uint8_t (*sim_call_lua_fn)(void *sim, int nargs, int nresults);
  uint8_t *sim, *sim_state;
  TValue *base, *top;
  int nargs, k, tail_nil = 1, state_val;

  if (!g_srv_spawn_prefab_ok || !sim_proxy || !L)
    return -1;
  sim = *(uint8_t *const *)sim_proxy;
  if (!sim)
    return -1;
  sim_state = *(uint8_t *const *)(sim + 0xb8);
  if (!sim_state)
    return -1;
  state_val = *(const int32_t *)(sim_state + 0x20);
  base = L->base;
  top  = L->top;
  if (state_val == 2) {
    setnilV(base);
    L->top = base + 1;
    return 1;
  }
  if (L != *(lua_State *const *)(sim + 0xb0))
    return -1;
  nargs = (int)(top - base) - 1;
  if (nargs < 1 || nargs > 5 || !tvisstr(&base[1]))
    return -1;
  for (k = 2; k <= nargs; k++) {
    if (!tvisnil(&base[k])) {
      tail_nil = 0;
      break;
    }
  }
  if (!sj_srv_sim_spawnprefab_args_ok(nargs, 1, tail_nil, state_val))
    return -1;

  {
    int err_ref = *(const int32_t *)(sim + 0x1a4);
    int rc;
    uint32_t guid;
    uint8_t *em, *ent, *nm;
    /* Resolve the live Lua closure on every spawn. A registry reference
       cannot detect a mod replacing this global after warmup. */
    L->top = base + 2;
    lua_rawgeti(L, LUA_REGISTRYINDEX, err_ref);
    lua_getfield(L, LUA_GLOBALSINDEX, "SpawnPrefabFromSim");
    lua_pushvalue(L, 2);
    rc = lua_pcall(L, 1, 1, 3);
    if (__builtin_expect(rc == 0, 1)) {
      TValue *res = L->top - 1;
      if (tvisnum(res))
        guid = (uint32_t)(int64_t)numV(res);
      else if (tvisint(res))
        guid = (uint32_t)intV(res);
      else
        guid = (uint32_t)luaL_checkinteger(L, -1);
      L->top = L->base + 2;
    } else {
      lua_remove(L, 3);
      lua_pushcfunction(L, sj_srv_sim_rethrow_lua_err);
      lua_insert(L, -2);
      /* Forward the captured error to the stock reporter once. Repeating
         SpawnPrefab here could duplicate side effects from a partial spawn. */
      (void)((sim_call_lua_fn)(g_srv_base + g_srv_rvas->direct.fn_sim_call_lua))(sim, 1, 0);
      L->top = L->base;
      setnilV(L->base);
      L->top = L->base + 1;
      return 1;
    }

    em = *(uint8_t **)(sim + 0x78);
    ent = em ? (uint8_t *)((em_get_guid_fn)(g_srv_base + g_srv_rvas->core.entmgr_get_by_guid))(em, guid)
             : NULL;
    if (ent) {
      ((ent_on_spawn_fn)(g_srv_base + g_srv_rvas->direct.fn_ent_on_spawned))(ent);
      nm = *(uint8_t **)(g_srv_base + g_srv_rvas->g_netmgr);
      if (nm && nm[0x309] != 0u) {
        uint8_t *nc = *(uint8_t **)(ent + 0x1d0);
        if (nc && *(void *const *)(nc + 0x68) == NULL)
          ((nm_ref_fn)(g_srv_base + g_srv_rvas->direct.fn_nm_reference))(nm, nc);
      }
      base = L->base;
      setnumV(base, (double)(*(const uint32_t *)(ent + 0x08)));
      L->top = base + 1;
      return 1;
    }
    base = L->base;
    setnilV(base);
    L->top = base + 1;
    return 1;
  }
}

static void sj_dst_opt_win64_server_on_lua_close(lua_State *L)
{
  if (g_srv_rvas && g_srv_rvas->is_client && g_srv_base && !sj_srv_is_pure_client())
    g_srv_opt2_host_dirty = 1;
  if (!L) fl_reset_tags();
  else fl_forget_orders();
  if (!L || G(L) == g_srv_lua_cache_g) {
    sj_srv_purge_lua_caches();
    return;
  }
  {
    global_State *g = G(L);
    int i;
    for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
      if (g_srv_luna[i].cached_g == g) {
        g_srv_luna[i].cached_g         = NULL;
        g_srv_luna[i].cached_reg_tab   = NULL;
        g_srv_luna[i].cached_reg_hmask = 0u;
        g_srv_luna[i].cached_mt_node   = NULL;
        g_srv_luna[i].cached_cn_str    = NULL;
        g_srv_luna[i].cached_mt        = NULL;
      }
    }
    sj_srv_pw_ro_reset_if_g(g);
  }
  sj_srv_fe_cell_snap_invalidate();
  sj_srv_rm3_preser_on_reset();
}

static void sj_srv_warm_lua_caches(lua_State *L)
{
  global_State *g = G(L);
  if (g_srv_lua_cache_g != g) {
    sj_srv_purge_lua_caches();
    g_srv_lua_cache_g = g;
  }
  if (g_srv_ents_key_ref == LUA_NOREF) {
    lua_pushliteral(L, "Ents");
    g_srv_ents_key_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  if (g_srv_entity_lo_ref == LUA_NOREF) {
    lua_pushliteral(L, "entity");
    g_srv_entity_lo_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  if (g_srv_entity_hi_ref == LUA_NOREF) {
    lua_pushliteral(L, "Entity");
    g_srv_entity_hi_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  if (g_srv_ent_mt_ref == LUA_NOREF) {
    lua_pushliteral(L, "Entity");
    lua_rawget(L, LUA_REGISTRYINDEX);
    if (tvistab(L->top - 1))
      g_srv_ent_mt_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    else
      lua_pop(L, 1);
  }
}

static inline int sj_srv_luna_mt_matches(lua_State *L, SjSrvLunaSlot *slot,
                                         const GCtab *mt)
{
  global_State *g = G(L);
  const TValue *reg_tv;
  const GCtab *reg_tab;

  if (!mt) return 0;
  reg_tv = registry(L);
  if (!tvistab(reg_tv)) return 0;
  reg_tab = tabV(reg_tv);

  /* O(1) mutation/rehash-safe cached registry Node* check. */
  if (__builtin_expect(slot->cached_g == g && slot->cached_mt_node != NULL &&
      reg_tab==slot->cached_reg_tab && reg_tab->hmask==slot->cached_reg_hmask &&
      (uintptr_t)slot->cached_mt_node-(uintptr_t)noderef(reg_tab->node)
         < (size_t)(reg_tab->hmask+1u)*sizeof(Node), 1)) {
    const Node *cn = slot->cached_mt_node;
    if (__builtin_expect(
            sj_srv_luna_cached_mt_valid(
                reg_tab, slot->cached_reg_tab,
                reg_tab->hmask, slot->cached_reg_hmask,
                cn,
                tvisstr(&cn->key) ? (const void *)strV(&cn->key) : NULL,
                slot->cached_cn_str,
                tvistab(&cn->val) ? 1 : 0,
                tvistab(&cn->val) ? (const void *)tabV(&cn->val) : NULL,
                mt), 1))
      return 1;
  }

  /* On a miss, reacquire the key. Registry and GC can change between calls. */
  slot->cached_g=g;
  slot->cached_mt_node=NULL;
  slot->cached_cn_str=NULL;
  lua_pushstring(L,slot->class_name);
  if(tvisstr(L->top-1)) slot->cached_cn_str=strV(L->top-1);
  lua_pop(L,1);
  reg_tv=registry(L);
  if(!slot->cached_cn_str || !tvistab(reg_tv)) return 0;
  reg_tab=tabV(reg_tv);
  {
    const Node *n = hashstr(reg_tab, slot->cached_cn_str);
    uint64_t ktv = ((uint64_t)LJ_TSTR << 47) | (uint64_t)(uintptr_t)slot->cached_cn_str;
    do {
      if (n->key.u64 == ktv) {
        if (tvistab(&n->val)) {
          const GCtab *found_mt = tabV(&n->val);
          slot->cached_reg_tab   = reg_tab;
          slot->cached_reg_hmask = reg_tab->hmask;
          slot->cached_mt_node   = n;
          slot->cached_mt        = found_mt;
          return (found_mt == mt) ? 1 : 0;
        }
        return 0;
      }
    } while ((n = nextnode(n)));
  }
  return 0;
}

static inline uint8_t sj_srv_clamp_col_u8(float v)
{
  float t = v * 255.0f + 0.5f;
  if (!(255.0f > t)) t = 255.0f;
  if (!(t > 0.0f)) t = 0.0f;
  return (uint8_t)(int32_t)t;
}

SJ_SRV_API uint32_t sj_srv_pack_rgba_f4(float r, float g, float b, float a)
{
  return (uint32_t)sj_srv_clamp_col_u8(r) |
         ((uint32_t)sj_srv_clamp_col_u8(g) << 8) |
         ((uint32_t)sj_srv_clamp_col_u8(b) << 16) |
         ((uint32_t)sj_srv_clamp_col_u8(a) << 24);
}

FL_GLOBAL int g_srv_anim_col_verified FL_INIT(0);

static inline uint8_t *sj_srv_comp_resolve(void *proxy);

static int sj_srv_luna_thunk_dispatch(lua_State *L, int idx)
{
  FL_ROUTE(1,NULL,L,idx);
  SjSrvLunaSlot *slot = &g_srv_luna[idx];
  if (!fl_vm_ok(L)) return slot->orig_thunk(L);
  ++fl_luna_calls;
  global_State *g = G(L);
  TValue *base = L->base;
  TValue *top  = L->top;

  if (top > base && tvisudata(base)) {
    GCudata *ud = udataV(base);
    const GCtab *mt = tabref(ud->metatable);
    if (mt && ud->len >= 0x18u && sj_srv_luna_mt_matches(L, slot, mt)) {
      base=L->base; top=L->top;
      const uint8_t *payload = (const uint8_t *)uddata(ud);
      const void *tag = *(void *const *)(payload + 0x08);
      void *obj = *(void *const *)(payload + 0x00);
      if (tag == (const void *)(g_srv_base + slot->tag_rva) && obj != NULL) {
        GCfunc *fn = curr_func(L);
        if (!isluafunc(fn) && fn->c.nupvalues >= 1u &&
            tvislightud(&fn->c.upvalue[0])) {
          const SjLunaReg *reg = (const SjLunaReg *)lightudV(g, &fn->c.upvalue[0]);
          if (reg && fl_reg_valid(idx,(uintptr_t)reg) && reg->mfunc) {
            uintptr_t reg_rva = (uintptr_t)reg - g_srv_base;
            /* Both the direct bridge and the zero-stack shortcut must decline
               before either path can consume a retired or reused object. */
            if (idx==SJ_WIN64_LUNA_ENTITY && !sj_srv_ent_resolve(obj)) {
              const uint8_t *p=(const uint8_t *)obj;
              const uint8_t *sim=*(const uint8_t *const *)(p+8);
              /* Same-generation GUID reuse must not retire the replacement.
                 A stale generation must first pass the game's own refresh. */
              if (reg_rva==g_srv_luna_fast.ent_retire &&
                  (!sim || *(const uint32_t *)(sim+0x80)==*(const uint32_t *)(p+0x14)))
                return fl_retire_fallback(L,obj,slot->orig_thunk);
              return slot->orig_thunk(L);
            }
            /* The component classes share cComponentProxy. Including Light here
               is essential during cave migration: a pending refresh must
               never be converted to a nil radius by the numeric leaf. */
            if (((idx>=SJ_WIN64_LUNA_TRANSFORM && idx<=SJ_WIN64_LUNA_NETWORK) ||
                 (idx>=SJ_WIN64_LUNA_SOUND && idx<=SJ_WIN64_LUNA_FOLLOWER)) &&
                !sj_srv_comp_resolve(obj))
              return slot->orig_thunk(L);
            ++fl_luna_hits;
            if ((fl_flags&FL_DIRECT) && g_srv_direct_verified) {
              int count=fl_try_direct(L,idx,reg_rva,obj);
              if (count>=0) { ++fl_direct_calls; return count; }
              base=L->base; top=L->top;
            }

            /* Opt 9 v3: Zero-stack-shift Entity (idx==0) inline fast paths. */
            if (idx == 0) {
              if (reg_rva == g_srv_luna_fast.ent_is_valid) {
                uint8_t *ent = sj_srv_ent_resolve(obj);
                /* Match Win64 cEntityProxy::IsValid: must also check mRetired (ent[0x20c] == 0). */
                setboolV(base, (ent != NULL && ent[0x20c] == 0u) ? 1 : 0);
                L->top = base + 1;
                return 1;
              } else if (reg_rva == g_srv_luna_fast.ent_has_tag &&
                         top == base + 2 && tvisstr(&base[1])) {
                uint8_t *ent = sj_srv_ent_resolve(obj);
                int has = 0;
                if (ent) {
                  const SjMsvcTagSet *ts = (const SjMsvcTagSet *)(ent + 0x150);
                  if (ts->count > 0u) {
                    const GCstr *s = strV(&base[1]);
                    has = sj_srv_tagset_has_tag(ts->data, ts->count,
                                                sj_srv_gcstr_klei_hash(s));
                  }
                }
                setboolV(base, has);
                L->top = base + 1;
                return 1;
              } else if (reg_rva == g_srv_luna_fast.ent_has_any_tag ||
                         reg_rva == g_srv_luna_fast.ent_has_all_tags) {
                int is_all = (reg_rva == g_srv_luna_fast.ent_has_all_tags);
                int nargs = (int)(top - base) - 1;
                if (nargs >= 1) {
                  uint8_t *ent = sj_srv_ent_resolve(obj);
                  if (!ent) {
                    setboolV(base, 0);
                    L->top = base + 1;
                    return 1;
                  }
                  {
                    const SjMsvcTagSet *ts = (const SjMsvcTagSet *)(ent + 0x150);
                    if (nargs == 1 && tvistab(&base[1])) {
                      const GCtab *t = tabV(&base[1]);
                      if (tabref(t->metatable) == NULL && t->hmask == 0u) {
                        uint32_t asz = t->asize, ti;
                        int ok_tbl = 1, res = is_all ? 1 : 0;
                        for (ti = 1u; ti < asz; ti++) {
                          cTValue *v = arrayslot(t, ti);
                          if (tvisnil(v)) break;
                          if (!tvisstr(v)) { ok_tbl = 0; break; }
                          {
                            const GCstr *s = strV(v);
                            int hit = (ts->count > 0u &&
                                       sj_srv_tagset_has_tag(ts->data, ts->count,
                                           sj_srv_gcstr_klei_hash(s)));
                            if (!is_all && hit) { res = 1; break; }
                            if (is_all && !hit) { res = 0; break; }
                          }
                        }
                        if (ok_tbl) {
                          setboolV(base, res);
                          L->top = base + 1;
                          return 1;
                        }
                      }
                    } else {
                      int k, ok_args = 1, res = is_all ? 1 : 0;
                      for (k = 1; k <= nargs; k++) {
                        if (!tvisstr(&base[k])) { ok_args = 0; break; }
                        {
                          const GCstr *s = strV(&base[k]);
                          int hit = (ts->count > 0u &&
                                     sj_srv_tagset_has_tag(ts->data, ts->count,
                                         sj_srv_gcstr_klei_hash(s)));
                          if (!is_all && hit) { res = 1; break; }
                          if (is_all && !hit) { res = 0; break; }
                        }
                      }
                      if (ok_args) {
                        setboolV(base, res);
                        L->top = base + 1;
                        return 1;
                      }
                    }
                  }
                }
              } else if ((reg_rva == g_srv_luna_fast.ent_get_parent ||
                          reg_rva == g_srv_luna_fast.ent_get_platform) && top == base + 1) {
                /* Opt 32 (Wave 12): Zero-stack-shift Entity:GetParent / GetPlatform via cached Ents. */
                uint8_t *ent = sj_srv_ent_resolve(obj);
                if (!ent) {
                  L->top = base;
                  return 0;
                }
                {
                  const uint8_t *target = *(const uint8_t *const *)(ent +
                      (reg_rva == g_srv_luna_fast.ent_get_parent ? 0xa0u : 0xc8u));
                  if (!target) {
                    setnilV(base);
                    L->top = base + 1;
                    return 1;
                  }
                  if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_ents_key_ref == LUA_NOREF, 0))
                    {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
                  const GCtab *ents = sj_current_plain_ents(L, g_srv_ents_key_ref);
                  if (ents) {
                    uint32_t tguid = *(const uint32_t *)(target + 0x08);
                    cTValue *tv = sj_lj_tab_getu32_fast(ents, tguid);
                    if (tv)
                      copyTV(L, base, tv);
                    else
                      setnilV(base);
                    L->top = base + 1;
                    return 1;
                  }
                }
              } else if (reg_rva == g_srv_luna_fast.ent_retire) {
                return fl_retire_fallback(L, obj, slot->orig_thunk);
              }
            } else if (idx == 2 && reg_rva == g_srv_luna_fast.phys_set_cmask) {
              /* Opt 27 (Opt 74D-1): Zero-stack-shift Physics:SetCollisionMask in Luna thunk. */
              typedef void (*phys_setmask_c_fn)(void *comp, uint16_t mask);
              uint8_t *comp = sj_srv_comp_resolve(obj);
              if (comp) {
                uint32_t mask = 0u;
                const TValue *p;
                int all_num = 1;
                for (p = base + 1; p < top; p++) {
                  if (!tvisnumber(p)) {
                    all_num = 0;
                    break;
                  }
                  mask |= (uint32_t)(int64_t)numberVnum(p);
                }
                if (all_num) {
                  ((phys_setmask_c_fn)(g_srv_base + g_srv_rvas->bullet.phys_set_cmask_cpp))(comp, (uint16_t)mask);
                  L->top = base;
                  return 0;
                }
              }
            } else if (idx == 3 && g_srv_anim_col_verified) {
              /* Opt 32 (Wave 12): Zero-stack-shift AnimState colour fast-paths with RGBA dedup! */
              if ((reg_rva == g_srv_luna_fast.anim_set_addcol ||
                   reg_rva == g_srv_luna_fast.anim_set_multcol) &&
                  top == base + 5 &&
                  tvisnumber(&base[1]) && tvisnumber(&base[2]) &&
                  tvisnumber(&base[3]) && tvisnumber(&base[4])) {
                typedef void (*anim_setcol_fn)(void *comp, uint32_t rgba);
                uint8_t *comp = sj_srv_comp_resolve(obj);
                if (comp) {
                  uint32_t rgba = sj_srv_pack_rgba_f4(
                      (float)numberVnum(&base[1]), (float)numberVnum(&base[2]),
                      (float)numberVnum(&base[3]), (float)numberVnum(&base[4]));
                  if (reg_rva == g_srv_luna_fast.anim_set_addcol) {
                    if (*(const uint32_t *)(comp + 0xac) != rgba)
                      ((anim_setcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_addcol))(comp, rgba);
                  } else {
                    if (*(const uint32_t *)(comp + 0xb0) != rgba)
                      ((anim_setcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_multcol))(comp, rgba);
                  }
                }
                L->top = base;
                return 0;
              } else if (reg_rva == g_srv_luna_fast.anim_ovr_multcol) {
                typedef void (*anim_ovrcol_fn)(void *comp, const uint32_t *rgba_or_null);
                if (top == base + 1 || (top >= base + 2 && tvisnil(&base[1]))) {
                  uint8_t *comp = sj_srv_comp_resolve(obj);
                  if (comp && (comp[0xe0] & 0x02u) != 0u)
                    ((anim_ovrcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_ovr_multcol))(comp, NULL);
                  L->top = base;
                  return 0;
                } else if (top == base + 5 &&
                           tvisnumber(&base[1]) && tvisnumber(&base[2]) &&
                           tvisnumber(&base[3]) && tvisnumber(&base[4])) {
                  uint8_t *comp = sj_srv_comp_resolve(obj);
                  if (comp) {
                    uint32_t rgba = sj_srv_pack_rgba_f4(
                        (float)numberVnum(&base[1]), (float)numberVnum(&base[2]),
                        (float)numberVnum(&base[3]), (float)numberVnum(&base[4]));
                    if ((comp[0xe0] & 0x02u) == 0u || *(const uint32_t *)(comp + 0xc0) != rgba)
                      ((anim_ovrcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_ovr_multcol))(comp, &rgba);
                  }
                  L->top = base;
                  return 0;
                }
              }
            } else if (idx == 6) {
              if (fl_tag_index && (fl_flags&FL_PROXY) && reg_rva==g_srv_luna_fast.sim_registered &&
                  fl_try_registered_empty(obj,L)) return 1;
              if (reg_rva == g_srv_luna_fast.sim_create_ent) {
                /* Warm Ents/"Entity"/mt_ref caches once per lua_State for Sim:CreateEntity Direct-Bridge. */
                if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_ents_key_ref == LUA_NOREF ||
                                     g_srv_ent_mt_ref == LUA_NOREF, 0))
                  {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
              } else if (reg_rva == g_srv_luna_fast.sim_spawn_prefab) {
                int r_sp = sj_srv_sim_spawn_prefab_luna(obj, L);
                if (r_sp >= 0)
                  return r_sp;
              } else if (reg_rva == g_srv_luna_fast.sim_find_ents && g_srv_entmgr_find != NULL) {
                /* Opt 27 (Opt 74D-1): Zero-stack-shift SimProxy:FindEntities in Luna thunk. */
                int r_fe = sj_srv_sim_find_entities_impl(obj, L, 1);
                if (r_fe >= 0)
                  return r_fe;
              }
            } else if ((fl_flags&FL_NV) && idx == 27 &&
                       *(const uintptr_t *)obj == (g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_NV_ENTITY].vtbl_rva)) {
              /* Opt 9 v3: Zero-stack-shift net_entity (idx==27) value / set / set_local fast paths. */
              uint8_t *nv = (uint8_t *)obj;
              if (reg_rva == g_srv_luna_fast.nv_ent_value && top == base + 1) {
                uint64_t nid = *(const uint64_t *)(nv + 0x40);
                if (nid == UINT64_MAX) {
                  setnilV(base);
                  L->top = base + 1;
                  return 1;
                }
                if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_ents_key_ref == LUA_NOREF, 0))
                  {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
                const GCtab *ents = sj_current_plain_ents(L, g_srv_ents_key_ref);
                if (ents) {
                  typedef void *(*nm_get_ent_fn)(void *nm, uint64_t netid);
                  void *nm = *(void *const *)(g_srv_base + g_srv_rvas->g_netmgr);
                  uint8_t *ent = nm
                      ? (uint8_t *)((nm_get_ent_fn)(g_srv_base + g_srv_rvas->nv.nm_get_ent_by_netid))(nm, nid)
                      : NULL;
                  if (!ent) {
                    setnilV(base);
                  } else {
                    uint32_t guid = *(const uint32_t *)(ent + 0x08);
                    cTValue *tv = sj_lj_tab_getu32_fast(ents, guid);
                    if (tv && !tvisnil(tv))
                      base[0].u64 = tv->u64;
                    else
                      setnilV(base);
                  }
                  L->top = base + 1;
                  return 1;
                }
              } else if (reg_rva == g_srv_luna_fast.nv_ent_set ||
                         reg_rva == g_srv_luna_fast.nv_ent_set_local) {
                uint64_t nid = UINT64_MAX;
                int resolved = 0;
                if (top == base + 1 || tvisnil(&base[1])) {
                  nid = UINT64_MAX;
                  resolved = 1;
                } else if (tvistab(&base[1])) {
                  if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_entity_lo_ref == LUA_NOREF, 0))
                    {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
                  GCstr *key = sj_binding_key(L, g_srv_entity_lo_ref, "entity");
                  if (key) {
                    cTValue *etv = sj_srv_lj_tab_getstr_fast(tabV(&base[1]), key);
                    if (etv && tvisudata(etv)) {
                      GCudata *eud = udataV(etv);
                      if (eud->len >= 0x18u) {
                        const uint8_t *eraw = (const uint8_t *)uddata(eud);
                        if (*(const void *const *)(eraw + 0x08) ==
                            (const void *)(g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_ENTITY].tag_rva)) {
                          void *eproxy = *(void *const *)(eraw + 0x00);
                          if (eproxy) {
                            uint8_t *ent = sj_srv_ent_resolve(eproxy);
                            if (ent) {
                              const uint8_t *nc = *(const uint8_t *const *)(ent + 0x1d0);
                              if (nc)
                                nid = *(const uint64_t *)(nc + 0x28);
                            }
                            resolved = 1;
                          }
                        }
                      }
                    }
                  }
                }
                if (resolved) {
                  if (reg_rva == g_srv_luna_fast.nv_ent_set) {
                    if (*(const uint64_t *)(nv + 0x40) != nid) {
                      *(uint64_t *)(nv + 0x40) = nid;
                      sj_srv_nv_mark_dirty(nv);
                    } else if (nv[0x08] & 0x04u) {
                      sj_srv_nv_mark_dirty(nv);
                    }
                  } else {
                    *(uint64_t *)(nv + 0x40) = nid;
                    if (nv[0x08] != 0x0bu)
                      nv[0x08] |= 0x0cu;
                  }
                  L->top = base;
                  return 0;
                }
              }
            }

            {
              TValue *p = base;
              TValue *end = top - 1;
              while (p < end) {
                *p = *(p + 1);
                p++;
              }
              L->top = end;
              if (fl_tag_index && idx==SJ_WIN64_LUNA_SIM && reg_rva==g_srv_luna_fast.sim_register_tags)
                return fl_observe_registration(obj,L,reg->mfunc);
              return reg->mfunc(obj, L);
            }
          }
        }
      }
    }
  }
  return slot->orig_thunk(L);
}

#define SJ_DEF_SRV_LUNA_THUNK(N) \
  static int sj_srv_luna_thunk_##N(lua_State *L) { return sj_srv_luna_thunk_dispatch(L, N); }
SJ_DEF_SRV_LUNA_THUNK(0)  SJ_DEF_SRV_LUNA_THUNK(1)  SJ_DEF_SRV_LUNA_THUNK(2)  SJ_DEF_SRV_LUNA_THUNK(3)
SJ_DEF_SRV_LUNA_THUNK(4)  SJ_DEF_SRV_LUNA_THUNK(5)  SJ_DEF_SRV_LUNA_THUNK(6)  SJ_DEF_SRV_LUNA_THUNK(7)
SJ_DEF_SRV_LUNA_THUNK(8)  SJ_DEF_SRV_LUNA_THUNK(9)  SJ_DEF_SRV_LUNA_THUNK(10) SJ_DEF_SRV_LUNA_THUNK(11)
SJ_DEF_SRV_LUNA_THUNK(12) SJ_DEF_SRV_LUNA_THUNK(13) SJ_DEF_SRV_LUNA_THUNK(14) SJ_DEF_SRV_LUNA_THUNK(15)
SJ_DEF_SRV_LUNA_THUNK(16) SJ_DEF_SRV_LUNA_THUNK(17) SJ_DEF_SRV_LUNA_THUNK(18) SJ_DEF_SRV_LUNA_THUNK(19)
SJ_DEF_SRV_LUNA_THUNK(20) SJ_DEF_SRV_LUNA_THUNK(21) SJ_DEF_SRV_LUNA_THUNK(22) SJ_DEF_SRV_LUNA_THUNK(23)
SJ_DEF_SRV_LUNA_THUNK(24) SJ_DEF_SRV_LUNA_THUNK(25) SJ_DEF_SRV_LUNA_THUNK(26) SJ_DEF_SRV_LUNA_THUNK(27)
SJ_DEF_SRV_LUNA_THUNK(28) SJ_DEF_SRV_LUNA_THUNK(29) SJ_DEF_SRV_LUNA_THUNK(30) SJ_DEF_SRV_LUNA_THUNK(31)
SJ_DEF_SRV_LUNA_THUNK(32)
#undef SJ_DEF_SRV_LUNA_THUNK

static int sj_srv_install_opt9_luna_thunks(void)
{
  static const uint8_t sig_thunk[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xec, 0x20, 0xba, 0x01, 0x00, 0x00, 0x00, 0x48
  };
  static const lua_CFunction hooks[SJ_SRV_LUNA_NCLASSES] = {
    sj_srv_luna_thunk_0,  sj_srv_luna_thunk_1,  sj_srv_luna_thunk_2,
    sj_srv_luna_thunk_3,  sj_srv_luna_thunk_4,  sj_srv_luna_thunk_5,
    sj_srv_luna_thunk_6,  sj_srv_luna_thunk_7,  sj_srv_luna_thunk_8,
    sj_srv_luna_thunk_9,  sj_srv_luna_thunk_10, sj_srv_luna_thunk_11,
    sj_srv_luna_thunk_12, sj_srv_luna_thunk_13, sj_srv_luna_thunk_14,
    sj_srv_luna_thunk_15, sj_srv_luna_thunk_16, sj_srv_luna_thunk_17,
    sj_srv_luna_thunk_18, sj_srv_luna_thunk_19, sj_srv_luna_thunk_20,
    sj_srv_luna_thunk_21, sj_srv_luna_thunk_22, sj_srv_luna_thunk_23,
    sj_srv_luna_thunk_24, sj_srv_luna_thunk_25, sj_srv_luna_thunk_26,
    sj_srv_luna_thunk_27, sj_srv_luna_thunk_28, sj_srv_luna_thunk_29,
    sj_srv_luna_thunk_30, sj_srv_luna_thunk_31, sj_srv_luna_thunk_32
  };
  static const uint8_t sig_addcol[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x39, 0x91, 0xac, 0x00, 0x00, 0x00, 0x74
  };
  static const uint8_t sig_multcol[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x39, 0x91, 0xb0, 0x00, 0x00, 0x00, 0x74
  };
  static const uint8_t sig_ovrcol[16] = {
    0x48, 0x83, 0xec, 0x28, 0x48, 0x85, 0xd2, 0x74,
    0x34, 0x44, 0x0f, 0xb6, 0x81, 0xe0, 0x00, 0x00
  };
  int installed = 0, i;

  if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_addcol, sig_addcol, sizeof(sig_addcol), "cAnimState::SetAddColour") &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_multcol, sig_multcol, sizeof(sig_multcol), "cAnimState::SetMultColour") &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_ovr_multcol, sig_ovrcol, sizeof(sig_ovrcol), "cAnimState::OverrideMultColour"))
    g_srv_anim_col_verified = 1;

  for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
    uintptr_t orig = 0;
    if (sj_srv_install_detour(g_srv_luna[i].thunk_rva, sig_thunk, sizeof(sig_thunk), 10,
                              (uintptr_t)hooks[i], &orig, g_srv_luna[i].class_name)) {
      g_srv_luna[i].orig_thunk = (lua_CFunction)orig;
      installed++;
    }
  }
  return installed;
}

/* =========================================================================
** Opt 10: Win64 Direct-Bridge (35 Verified Zero-Lua-Reentry C++ Leaves)
** ========================================================================= */

#include "../../profiles/proxy.inc"

/* --- Entity leaves (6) --- */
SJ_SRV_API int32_t sj_srv_dir_ent_get_guid(void *proxy, double *out)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (!ent)
    return 0; /* nil */
  out[0] = (double)(*(const uint32_t *)(ent + 0x08));
  return 1;
}

SJ_SRV_API int32_t sj_srv_dir_ent_is_valid(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  return (ent != NULL && ent[0x20c] == 0) ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_dir_ent_is_awake(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  return (ent != NULL && ent[0x1c4] == 0) ? 1 : 0;
}

static int32_t sj_srv_dir_ent_is_visible(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (!ent)
    return -1; /* stock returns 0 values (nil), deopt to preserve */
  return (ent[0x128] != 0) ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_dir_ent_has_tag(void *proxy, uint32_t hash)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  const uint8_t *ts;
  uint32_t cnt;
  const uint32_t *data;
  if (!ent)
    return 0;
  ts = ent + 0x150;
  cnt = *(const uint32_t *)(ts + 0x40);
  if (cnt == 0)
    return 0;
  data = *(const uint32_t *const *)(ts + 0x30);
  return sj_srv_tagset_has_tag(data, cnt, hash);
}

SJ_SRV_API int32_t sj_srv_dir_ent_set_in_limbo(void *proxy, int32_t val)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent)
    ent[0x1c8] = (val != 0) ? 1 : 0;
  return 0;
}

/* --- Transform leaves (5) --- */
static int32_t sj_srv_dir_tr_get_wpos(void *proxy, double *out3)
{
  typedef const float *(*cnode_pos_fn)(void *node);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  void *node;
  void *const *vtbl;
  const float *v;
  if (!comp) return -1;
  node = comp + 0x20;
  vtbl = *(void *const *const *)node;
  v = ((cnode_pos_fn)vtbl[7])(node); /* +0x38: GetWorldPosition */
  out3[0] = (double)v[0];
  out3[1] = (double)v[1];
  out3[2] = (double)v[2];
  return 0;
}

static int32_t sj_srv_dir_tr_get_lpos(void *proxy, double *out3)
{
  typedef const float *(*cnode_pos_fn)(void *node);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  void *node;
  void *const *vtbl;
  const float *v;
  if (!comp) return -1;
  node = comp + 0x20;
  vtbl = *(void *const *const *)node;
  v = ((cnode_pos_fn)vtbl[6])(node); /* +0x30: GetLocalPosition */
  out3[0] = (double)v[0];
  out3[1] = (double)v[1];
  out3[2] = (double)v[2];
  return 0;
}

SJ_SRV_API int32_t sj_srv_dir_tr_get_scale(void *proxy, double *out3)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out3[0] = (double)(*(const float *)(comp + 0x70));
  out3[1] = (double)(*(const float *)(comp + 0x74));
  out3[2] = (double)(*(const float *)(comp + 0x78));
  return 0;
}

static int32_t sj_srv_dir_tr_get_rot(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float deg2rad;
  if (!comp || !out) return -1;
  deg2rad = *(const float *)(g_srv_base + g_srv_rvas->direct.const_deg2rad);
  out[0] = (double)(*(const float *)(comp + 0x88) / deg2rad);
  return 1;
}

/* DST 768513. FollowSymbol may run a Lua callback synchronously. The
   original Luna call owns the reentrant path. Decide before any mutation. */
static inline int fl_transform_has_followers(const uint8_t *ent)
{
  return !ent || *(void *const *)(ent + 0xd8) != *(void *const *)(ent + 0xe0);
}

static int32_t sj_srv_dir_tr_update(void *proxy)
{
  typedef void (*tr_upd_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || fl_transform_has_followers(*(const uint8_t *const *)(comp + 0x18)))
    return -1;
  ((tr_upd_fn)(g_srv_base + g_srv_rvas->direct.fn_tr_update))(comp);
  return 0;
}

/* --- Physics leaves (8) --- */
SJ_SRV_API int32_t sj_srv_dir_phys_get_radius(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + FL_PH_RADIUS));
  return 1;
}

static int32_t sj_srv_dir_phys_get_mass(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + FL_PH_MASS));
  return 1;
}

static int32_t sj_srv_dir_phys_is_active(void *proxy)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return (comp[FL_PH_ACTIVE] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_phys_get_cmask(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int16_t *)(comp + FL_PH_MASK));
  return 1;
}

static int32_t sj_srv_dir_phys_get_cgroup(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int16_t *)(comp + FL_PH_GROUP));
  return 1;
}

SJ_SRV_API int32_t sj_srv_dir_phys_get_motor_vel(void *proxy, double *out3)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out3[0] = (double)(*(const float *)(comp + FL_PH_MOTOR_X));
  out3[1] = (double)(*(const float *)(comp + FL_PH_MOTOR_Y));
  out3[2] = (double)(*(const float *)(comp + FL_PH_MOTOR_Z));
  return 0;
}

static int32_t sj_srv_dir_phys_get_vel(void *proxy, double *out3)
{
  typedef float *(*phys_getvel_fn)(void *comp, float out[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp) return -1;
  ((phys_getvel_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_get_vel))(comp, v);
  out3[0] = (double)v[0];
  out3[1] = (double)v[1];
  out3[2] = (double)v[2];
  return 0;
}

static int32_t sj_srv_dir_phys_get_motor_speed(void *proxy, double *out)
{
  typedef float (*phys_mspeed_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((phys_mspeed_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_get_mspeed))(comp);
  return 1;
}

/* --- AnimState leaves (9) --- */
SJ_SRV_API int32_t sj_srv_dir_anim_is_cur(void *proxy, uint32_t hash)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return (*(const uint32_t *)(comp + 0x30) == hash) ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_dir_anim_get_facing(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int32_t *)(comp + 0x118));
  return 1;
}

static int32_t sj_srv_dir_anim_done(void *proxy)
{
  typedef uint8_t (*anim_done_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return ((anim_done_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_done))(comp) ? 1 : 0;
}

static int32_t sj_srv_dir_anim_get_len(void *proxy, double *out)
{
  typedef float (*anim_len_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((anim_len_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_len))(comp);
  return 1;
}

static int32_t sj_srv_dir_anim_get_time(void *proxy, double *out)
{
  typedef float (*anim_time_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((anim_time_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_time))(comp);
  return 1;
}

static int32_t sj_srv_dir_anim_get_nframes(void *proxy, double *out)
{
  typedef uint32_t (*anim_nfr_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((anim_nfr_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_nframes))(comp);
  return 1;
}

static int32_t sj_srv_dir_anim_get_frame(void *proxy, double *out)
{
  typedef uint32_t (*anim_fr_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint32_t fr, sentinel;
  if (!comp) return -1;
  fr = ((anim_fr_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_frame))(comp);
  sentinel = *(const uint32_t *)(g_srv_base + g_srv_rvas->direct.const_anim_noframe);
  if (fr == sentinel)
    return 0; /* nil */
  out[0] = (double)fr;
  return 1;
}

static int32_t sj_srv_dir_anim_set_dtmult(void *proxy, double mult)
{
  typedef void (*anim_dt_fn)(void *comp, float v);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((anim_dt_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dtmult))(comp, (float)mult);
  return 0;
}

static int32_t sj_srv_dir_anim_set_raytest(void *proxy, int32_t flag)
{
  typedef void (*anim_rt_fn)(void *comp, uint8_t v);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((anim_rt_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_raytest))(comp, flag ? 1 : 0);
  return 0;
}

/* --- Network leaf (1) --- */
static int32_t sj_srv_dir_net_get_netid(void *proxy, double *out)
{
  typedef uint64_t (*net_id_fn)(void *rep);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  void *rep;
  void *const *vtbl;
  if (!comp) return -1;
  rep = comp + 0x20;
  vtbl = *(void *const *const *)rep;
  out[0] = (double)((net_id_fn)vtbl[3])(rep); /* +0x18 */
  return 1;
}

/* --- Map leaves (2) --- */
static double sj_srv_dir_map_get_tile(void *proxy, double x, double y, double z)
{
  typedef uint16_t (*map_tile_fn)(void *comp, const float pos[3]);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  if (!comp || !*(void *const *)(comp + 0x1a0))
    return 0.0;
  pos[0] = (float)x;
  pos[1] = (float)y;
  pos[2] = (float)z;
  return (double)((map_tile_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_tile))(comp, pos);
}

static int32_t sj_srv_dir_map_is_vground(void *proxy, double x, double y, double z)
{
  typedef uint8_t (*map_vg_fn)(void *comp, const float pos[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float pos[3];
  if (!comp) return -1;
  pos[0] = (float)x;
  pos[1] = (float)y;
  pos[2] = (float)z;
  return ((map_vg_fn)(g_srv_base + g_srv_rvas->direct.fn_map_is_vground))(comp, pos) ? 1 : 0;
}

/* --- Sim leaves (4) --- */
static int32_t sj_srv_dir_sim_get_tick(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const uint32_t *)(sim + 0x90));
  return 1;
}

static int32_t sj_srv_dir_sim_get_step(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const uint32_t *)(sim + 0x80));
  return 1;
}

static int32_t sj_srv_dir_sim_get_ticktime(void *proxy, double *out)
{
  (void)proxy;
  out[0] = *(const double *)(g_srv_base + g_srv_rvas->direct.const_ticktime);
  return 1;
}

static int32_t sj_srv_dir_sim_get_nents(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  uint8_t *em;
  uintptr_t b, e;
  if (!sim) return -1;
  em = *(uint8_t **)(sim + 0x78);
  if (!em) return -1;
  b = *(const uintptr_t *)(em + 0xe0);
  e = *(const uintptr_t *)(em + 0xe8);
  out[0] = (double)((uint32_t)((e - b) >> 3));
  return 1;
}

/* --- Opt 64A / Opt 61B: Mandatory zero-Lua-reentry safety kernels --- */
typedef void (*sj_srv_phys_upd_act_fn)(void *comp, uint8_t notify_lua);
FL_GLOBAL sj_srv_phys_upd_act_fn g_orig_srv_phys_update_active FL_INIT(NULL);
FL_GLOBAL int g_srv_phys_update_active_hooked FL_INIT(0);
FL_GLOBAL int g_srv_phys_suppress_wake_lua FL_INIT(0);
FL_GLOBAL int g_srv_phys_in_direct_bridge FL_INIT(0);

/* Pinned read-only GC pointers populated outside Direct-Bridge (in
   sj_srv_phys_update_active_hook on normal engine/Lua wakes) so Direct-Bridge
   Physics helpers can prove OnPhysicsWake is a literal no-op with ZERO Lua
   C-API calls and ZERO writes to L! All pinned objects are rooted in
   LUA_REGISTRYINDEX (ABA-proof) and cleared on lua_close / state switch. */
FL_GLOBAL lua_State    *g_srv_pw_ro_L FL_INIT(NULL);
FL_GLOBAL global_State *g_srv_pw_ro_g FL_INIT(NULL);
FL_GLOBAL const GCtab  *g_srv_pw_ro_ents FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_ents FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_onpw FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_comps FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_index FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_under FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_metatable FL_INIT(NULL);
FL_GLOBAL const GCstr  *fl_wake_names[3];
FL_GLOBAL const GCfunc *fl_wake_builtins[3];
FL_GLOBAL const void   *g_srv_pw_ro_stock_fn FL_INIT(NULL);
FL_GLOBAL const void   *g_srv_pw_ro_class_idx FL_INIT(NULL);
FL_GLOBAL int           g_srv_pw_ro_stock_bad FL_INIT(0);
FL_GLOBAL int           g_srv_pw_ro_cidx_tries FL_INIT(0);

static void sj_srv_pw_ro_reset(void)
{
  g_srv_pw_ro_L          = NULL;
  g_srv_pw_ro_g          = NULL;
  g_srv_pw_ro_ents       = NULL;
  g_srv_pw_ro_str_ents   = NULL;
  g_srv_pw_ro_str_onpw   = NULL;
  g_srv_pw_ro_str_comps  = NULL;
  g_srv_pw_ro_str_index  = NULL;
  g_srv_pw_ro_str_under  = NULL;
  g_srv_pw_ro_str_metatable = NULL;
  memset(fl_wake_names, 0, sizeof fl_wake_names);
  memset(fl_wake_builtins, 0, sizeof fl_wake_builtins);
  g_srv_pw_ro_stock_fn   = NULL;
  g_srv_pw_ro_class_idx  = NULL;
  g_srv_pw_ro_stock_bad  = 0;
  g_srv_pw_ro_cidx_tries = 0;
}

static void sj_srv_pw_ro_reset_if_g(global_State *g)
{
  if (g_srv_pw_ro_g == g)
    sj_srv_pw_ro_reset();
}

/* Exact Win64 Build 768513 active-state predicate matching
   cPhysicsComponent::UpdateActiveState (srv 0x09a040 / cli 0x0a5850, +0x1d..+0x52). */
SJ_SRV_API int sj_srv_phys_should_be_active(const uint8_t *phys)
{
  const uint8_t *ent;
  if (!phys || phys[FL_PH_ACTIVE] == 0)
    return 0;
  ent = *(const uint8_t *const *)(phys + 0x18);
  if (!ent)
    return 0;
  if (*(const uint16_t *)(phys + FL_PH_WAKE_COUNT) == 0 &&
      ent[0x1c4] != 0 &&
      phys[FL_PH_KEEP_ON_SLEEP] == 0)
    return 0;
  if (*(void *const *)(ent + 0xa0) != NULL)
    return 0;
  return 1;
}

/* Exact Win64 Build 768513 Bullet membership check: btRigidBody::m_broadphaseHandle
   is at body + 0xc8 on MSVC x64 (srv 0x09a040 / cli 0x0a5850, +0x54/+0x81). */
SJ_SRV_API int sj_srv_phys_is_in_world_now(const uint8_t *phys)
{
  const uint8_t *body;
  if (!phys)
    return 0;
  body = *(const uint8_t *const *)(phys + FL_PH_BODY);
  if (!body)
    return 0;
  return (*(void *const *)(body + 0xc8) != NULL) ? 1 : 0;
}

/* Opt 64A / Opt 61B: Exact zero-Lua-reentry decision kernel for Direct-Bridge
   Physics methods that call UpdateActiveState (SetShape / SetActive /
   SetDontRemoveOnSleep).
   Returns:
      0 -> zero Lua callback possible; run directly on IR_CALLXS
      1 -> wake transition with OnPhysicsWake proven no-op; suppress notify_lua
     -1 -> deopt cleanly to Lua C-call so OnPhysicsWake/OnPhysicsSleep runs */
SJ_SRV_API int sj_srv_phys_direct_action_decide(int has_body, int in_world,
                                                int want_after, int notify_lua,
                                                int wake_skip_proven)
{
  if (!has_body)
    return 0; /* UpdateActiveState returns immediately at +0x17. */
  if (want_after) {
    if (in_world)
      return 0; /* Already active -> UpdateActiveState returns at +0x5c. */
    if (!notify_lua)
      return 0; /* notify_lua == 0 -> no Lua call. */
    if (wake_skip_proven)
      return 1; /* OnPhysicsWake proven no-op -> suppress notify_lua! */
    return -1;  /* Fall back to Lua C-call so OnPhysicsWake runs synchronously. */
  } else {
    if (!in_world)
      return 0; /* Already inactive -> UpdateActiveState returns at +0x89. */
    if (!notify_lua)
      return 0; /* notify_lua == 0 -> no Lua call. */
    return -1;  /* Sleep transition -> fall back to Lua C-call for OnPhysicsSleep. */
  }
}

/* Opt 62A: Bounded read-only __index metatable-chain step decision kernel. */
SJ_SRV_API int sj_srv_pw_ro_chain_decide_step(int has_key, int has_mt, int idx_kind,
                                              int depth, int max_depth)
{
  if (has_key)
    return 0; /* Key present -> callback may be defined -> fallback! */
  if (!has_mt)
    return 1; /* No metatable -> guaranteed nil! */
  if (idx_kind == 0)
    return 1; /* Metatable has NO __index (e.g. Class mt = {__call=...}) -> nil! */
  if (depth + 1 >= max_depth)
    return 0; /* Cycle or deep chain -> cannot prove -> fallback! */
  if (idx_kind == 1)
    return 2; /* Follow table __index. */
  if (idx_kind == 2)
    return 3; /* Follow Class(props) __index closure (check "_" + advance to mt). */
  return 0;   /* Unknown __index function/value -> fallback! */
}

static inline int sj_srv_pw_ro_tab_has_key(const GCtab *t, const GCstr *key)
{
  cTValue *tv = sj_srv_lj_tab_getstr_fast(t, key);
  return (tv != NULL && !tvisnil(tv)) ? 1 : 0;
}

/* Bounded read-only __index chain walker matching LuaJIT lj_meta_tget +
   scripts/class.lua:__index (line 28). Returns 1 ONLY when proven that
   t[key] == nil with ZERO Lua API calls and ZERO mutations to L! */
static int sj_srv_pw_ro_chain_lacks_key(const GCtab *t, const GCstr *key, int max_depth)
{
  const GCtab *cur = t;
  int depth;
  if (!cur)
    return 1;
  for (depth = 0; depth < max_depth; depth++) {
    int has_key = sj_srv_pw_ro_tab_has_key(cur, key);
    const GCtab *mt = tabref(cur->metatable);
    cTValue *idx_tv = NULL;
    int idx_kind = 0;
    int step;
    if (mt) {
      if (!g_srv_pw_ro_str_index)
        return 0;
      idx_tv = sj_srv_lj_tab_getstr_fast(mt, g_srv_pw_ro_str_index);
      if (!idx_tv || tvisnil(idx_tv))
        idx_kind = 0;
      else if (tvistab(idx_tv))
        idx_kind = 1;
      else if (tvisfunc(idx_tv) && g_srv_pw_ro_class_idx != NULL &&
               (const void *)funcV(idx_tv) == g_srv_pw_ro_class_idx)
        idx_kind = 2;
      else
        idx_kind = 3;
    }
    step = sj_srv_pw_ro_chain_decide_step(has_key, mt != NULL, idx_kind, depth, max_depth);
    if (step == 1)
      return 1;
    if (step == 0)
      return 0;
    if (step == 2) {
      cur = tabV(idx_tv);
    } else { /* step == 3: Class(props) __index closure: check "_" then getmetatable(cur) */
      cTValue *utv;
      const GCtab *ut;
      if (!g_srv_pw_ro_str_under || !g_srv_pw_ro_str_metatable ||
          sj_srv_pw_ro_tab_has_key(mt, g_srv_pw_ro_str_metatable) ||
          tabref(funcV(idx_tv)->c.env) != tabref(g_srv_pw_ro_L->env))
        return 0;
      utv = sj_srv_lj_tab_getstr_fast(cur, g_srv_pw_ro_str_under);
      if (!utv || !tvistab(utv))
        return 0; /* Missing/non-table "_" would error in __index -> fallback */
      /* An indirect or cyclic property store is not a plain Class(props). */
      ut = tabV(utv);
      if (tabref(ut->metatable) != NULL || sj_srv_pw_ro_tab_has_key(ut, key))
        return 0;
      cur = mt;
    }
  }
  return 0;
}

/* 100% READ-ONLY proof that scripts/mainfunctions.lua:OnPhysicsWake(guid) is a
   literal no-op. Zero Lua C-API calls, zero stack/GC mutations, 100% mod-safe
   (dynamically re-verifies _G.OnPhysicsWake == stock_fn and _G.Ents == ents). */
static int sj_srv_phys_can_skip_wake_readonly(const uint8_t *comp)
{
  const uint8_t *ent, *sim;
  lua_State *L;
  uint32_t guid;
  const GCtab *env, *inst, *comps;
  cTValue *tv;

  if (!comp || !g_srv_pw_ro_L || g_srv_pw_ro_stock_bad ||
      !g_srv_pw_ro_ents || !g_srv_pw_ro_str_onpw ||
      !g_srv_pw_ro_str_comps || !g_srv_pw_ro_stock_fn)
    return 0;
  ent = *(const uint8_t *const *)(comp + 0x18);
  if (!ent) return 0;
  sim = *(const uint8_t *const *)(ent + 0xf0);
  if (!sim) return 0;
  L = *(lua_State *const *)(sim + 0xb0);
  if (L != g_srv_pw_ro_L || L != fl_owner || GetCurrentThreadId()!=fl_owner_thread)
    return 0;

  env = tabref(L->env);
  if (!env) return 0;
  tv = sj_srv_lj_tab_getstr_fast(env, g_srv_pw_ro_str_onpw);
  if (!tv || !tvisfunc(tv) || (const void *)funcV(tv) != g_srv_pw_ro_stock_fn ||
      tabref(funcV(tv)->c.env) != env || !g_srv_pw_ro_str_ents)
    return 0;
  /* A mod can replace a builtin or the closure environment after warmup. */
  for (int k=0; k<3; ++k) {
    if (!fl_wake_names[k] || !fl_wake_builtins[k]) return 0;
    tv = sj_srv_lj_tab_getstr_fast(env, fl_wake_names[k]);
    if (!tv || !tvisfunc(tv) || funcV(tv) != fl_wake_builtins[k]) return 0;
  }
  if (g_srv_pw_ro_str_ents) {
    cTValue *etv = sj_srv_lj_tab_getstr_fast(env, g_srv_pw_ro_str_ents);
    if (!etv || !tvistab(etv) || tabV(etv) != g_srv_pw_ro_ents)
      return 0;
  }
  if (tabref(g_srv_pw_ro_ents->metatable) != NULL)
    return 0;

  guid = *(const uint32_t *)(ent + 0x08);
  tv = sj_lj_tab_getu32_fast(g_srv_pw_ro_ents, guid);
  if (!tv || tvisnil(tv))
    return 1; /* Ents[guid] == nil -> OnPhysicsWake is a no-op! */
  if (!tvistab(tv))
    return 0;
  inst = tabV(tv);
  if (!sj_srv_pw_ro_chain_lacks_key(inst, g_srv_pw_ro_str_onpw, 6))
    return 0;

  tv = sj_srv_lj_tab_getstr_fast(inst, g_srv_pw_ro_str_comps);
  if (!tv || !tvistab(tv))
    return 0;
  comps = tabV(tv);
  if (tabref(comps->metatable) != NULL)
    return 0;

  /* Single-pass scan over inst.components */
  {
    uint32_t i, asz = comps->asize, hm = comps->hmask;
    if (asz > 0) {
      const TValue *arr = tvref(comps->array);
      for (i = 0; i < asz; i++) {
        if (!tvisnil(&arr[i])) {
          if (!tvistab(&arr[i]) ||
              !sj_srv_pw_ro_chain_lacks_key(tabV(&arr[i]), g_srv_pw_ro_str_onpw, 6))
            return 0;
        }
      }
    }
    if (hm > 0) {
      const Node *nd = noderef(comps->node);
      for (i = 0; i <= hm; i++) {
        if (!tvisnil(&nd[i].val)) {
          if (!tvistab(&nd[i].val) ||
              !sj_srv_pw_ro_chain_lacks_key(tabV(&nd[i].val), g_srv_pw_ro_str_onpw, 6))
            return 0;
        }
      }
    } else {
      const Node *nd = noderef(comps->node);
      if (!tvisnil(&nd[0].val)) {
        if (!tvistab(&nd[0].val) ||
            !sj_srv_pw_ro_chain_lacks_key(tabV(&nd[0].val), g_srv_pw_ro_str_onpw, 6))
          return 0;
      }
    }
  }
  return 1;
}

static int sj_srv_pw_ent_has_func_index_ro(uint32_t guid)
{
  cTValue *tv;
  const GCtab *inst, *comps;
  uint32_t i, asz, hm;
  if (!g_srv_pw_ro_ents || !g_srv_pw_ro_str_comps || !g_srv_pw_ro_str_index)
    return 0;
  if (tabref(g_srv_pw_ro_ents->metatable) != NULL)
    return 0;
  tv = sj_lj_tab_getu32_fast(g_srv_pw_ro_ents, guid);
  if (!tv || !tvistab(tv)) return 0;
  inst = tabV(tv);
  tv = sj_srv_lj_tab_getstr_fast(inst, g_srv_pw_ro_str_comps);
  if (!tv || !tvistab(tv)) return 0;
  comps = tabV(tv);
  if (tabref(comps->metatable) != NULL) return 0;
  asz = comps->asize;
  if (asz > 0) {
    const TValue *arr = tvref(comps->array);
    for (i = 0; i < asz; i++) {
      if (tvistab(&arr[i])) {
        const GCtab *mt = tabref(tabV(&arr[i])->metatable);
        if (mt) {
          cTValue *itv = sj_srv_lj_tab_getstr_fast(mt, g_srv_pw_ro_str_index);
          if (itv && tvisfunc(itv)) return 1;
        }
      }
    }
  }
  hm = comps->hmask;
  {
    const Node *nd = noderef(comps->node);
    for (i = 0; i <= hm; i++) {
      if (tvistab(&nd[i].val)) {
        const GCtab *mt = tabref(tabV(&nd[i].val)->metatable);
        if (mt) {
          cTValue *itv = sj_srv_lj_tab_getstr_fast(mt, g_srv_pw_ro_str_index);
          if (itv && tvisfunc(itv)) return 1;
        }
      }
    }
  }
  return 0;
}

/* Require the stock chunk identity and the line of this supported build.
   A similarly named mod chunk must not qualify as the stock implementation. */
static int fl_stock_chunk(const char *s, const char *name)
{
  if (!s) return 0;
  if (*s=='@') ++s;
  if (!strncmp(s, "scripts/", 8) || !strncmp(s, "scripts\\", 8)) s+=8;
  return strcmp(s, name)==0;
}

static void sj_srv_pw_discover_class_index(lua_State *L, uint32_t guid)
{
  int base_top;
  int comp_checked = 0;

  if (!L || !g_srv_pw_ro_ents || g_srv_pw_ro_class_idx != NULL)
    return;
  if (g_srv_pw_ro_cidx_tries >= 64)
    return;
  g_srv_pw_ro_cidx_tries++;
  if (!lua_checkstack(L, 10))
    return;
  base_top = lua_gettop(L);

  lua_pushliteral(L, "Ents");
  lua_rawget(L, LUA_GLOBALSINDEX);
  if (!lua_istable(L, -1)) {
    lua_settop(L, base_top);
    return;
  }
  if (guid <= (uint32_t)INT32_MAX) {
    lua_rawgeti(L, -1, (int)guid);
  } else {
    lua_pushnumber(L, (lua_Number)guid);
    lua_rawget(L, -2);
  }
  if (!lua_istable(L, -1)) {
    lua_settop(L, base_top);
    return;
  }
  lua_pushliteral(L, "components");
  lua_rawget(L, -2);
  if (!lua_istable(L, -1)) {
    lua_settop(L, base_top);
    return;
  }
  lua_pushnil(L);
  while (comp_checked < 32 && lua_next(L, -2) != 0) {
    comp_checked++;
    if (lua_istable(L, -1) && lua_getmetatable(L, -1)) {
      lua_pushliteral(L, "__index");
      lua_rawget(L, -2);
      if (lua_isfunction(L, -1) && tvisfunc(L->top - 1)) {
        const void *fn_ptr = (const void *)funcV(L->top - 1);
        lua_Debug ar;
        memset(&ar, 0, sizeof(ar));
        lua_pushvalue(L, -1);
        if (lua_getinfo(L, ">S", &ar) &&
            fl_stock_chunk(ar.source, "class.lua") &&
            ar.linedefined == 28) {
          g_srv_pw_ro_class_idx = fn_ptr;
          lua_pushvalue(L, -1);
          (void)luaL_ref(L, LUA_REGISTRYINDEX);
          lua_settop(L, base_top);
          return;
        }
      }
      lua_pop(L, 2); /* __index + mt */
    }
    lua_pop(L, 1); /* value; keep key for lua_next */
  }
  lua_settop(L, base_top);
}

/* Called ONLY outside Direct-Bridge (from sj_srv_phys_update_active_hook right
   before stock UpdateActiveState invokes lua_getfield("OnPhysicsWake")). */
static void sj_srv_pw_ro_try_init(lua_State *L, uint32_t guid)
{
  int top;
  const void *stock_fn = NULL;
  const GCtab *ents_t = NULL;

  if (!L)
    return;
  if (g_srv_pw_ro_L == L) {
    if (!g_srv_pw_ro_stock_bad && g_srv_pw_ro_class_idx == NULL &&
        g_srv_pw_ro_cidx_tries < 64 && sj_srv_pw_ent_has_func_index_ro(guid)) {
      sj_srv_pw_discover_class_index(L, guid);
    }
    return;
  }

  sj_srv_pw_ro_reset();
  if (!lua_checkstack(L, 10))
    return;
  top = lua_gettop(L);

  /* Raw global lookups avoid strict.lua __index errors during early bootstrap. */
  lua_pushliteral(L, "OnPhysicsWake");
  lua_rawget(L, LUA_GLOBALSINDEX);
  if (!lua_isfunction(L, -1) || !tvisfunc(L->top - 1)) {
    lua_settop(L, top);
    return;
  }
  stock_fn = (const void *)funcV(L->top - 1);
  {
    lua_Debug ar;
    memset(&ar, 0, sizeof(ar));
    lua_pushvalue(L, -1);
    if (!lua_getinfo(L, ">S", &ar) ||
        !fl_stock_chunk(ar.source, "mainfunctions.lua") || ar.linedefined != 759) {
      /* Mod replaced _G.OnPhysicsWake -> never skip on this L. */
      g_srv_pw_ro_L = L;
      g_srv_pw_ro_g = G(L);
      g_srv_pw_ro_stock_bad = 1;
      lua_settop(L, top);
      return;
    }
  }

  lua_pushliteral(L, "Ents");
  lua_rawget(L, LUA_GLOBALSINDEX);
  if (!tvistab(L->top - 1)) {
    lua_settop(L, top);
    return;
  }
  ents_t = tabV(L->top - 1);
  if (tabref(ents_t->metatable) != NULL) {
    lua_settop(L, top);
    return;
  }

  /* Pin Ents + stock OnPhysicsWake closure + interned keys in LUA_REGISTRYINDEX
     so GC can never collect or reuse their pointers while L is alive. */
  (void)luaL_ref(L, LUA_REGISTRYINDEX); /* pops Ents */
  (void)luaL_ref(L, LUA_REGISTRYINDEX); /* pops OnPhysicsWake */

  lua_pushliteral(L, "Ents");
  g_srv_pw_ro_str_ents = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "OnPhysicsWake");
  g_srv_pw_ro_str_onpw = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "components");
  g_srv_pw_ro_str_comps = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "__index");
  g_srv_pw_ro_str_index = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "_");
  g_srv_pw_ro_str_under = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "__metatable");
  g_srv_pw_ro_str_metatable = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  for (int k=0; k<3; ++k) {
    static const char *const names[] = { "pairs", "rawget", "getmetatable" };
    lua_pushstring(L, names[k]);
    fl_wake_names[k] = strV(L->top - 1);
    lua_pushvalue(L, -1);
    lua_rawget(L, LUA_GLOBALSINDEX);
    if (tvisfunc(L->top - 1) && isffunc(funcV(L->top - 1)))
      fl_wake_builtins[k] = funcV(L->top - 1);
    (void)luaL_ref(L, LUA_REGISTRYINDEX);
    (void)luaL_ref(L, LUA_REGISTRYINDEX);
  }
  g_srv_pw_ro_ents      = ents_t;
  g_srv_pw_ro_stock_fn  = stock_fn;
  g_srv_pw_ro_stock_bad = 0;
  g_srv_pw_ro_L         = L;
  g_srv_pw_ro_g         = G(L);

  lua_settop(L, top);

  if (sj_srv_pw_ent_has_func_index_ro(guid))
    sj_srv_pw_discover_class_index(L, guid);
}

/* Detour on cPhysicsComponent::UpdateActiveState (srv 0x09a040 / cli 0x0a5850):
   1. When g_srv_phys_suppress_wake_lua == 1 (called from guarded Direct-Bridge
      SetActive/SetDontRemoveOnSleep/SetShape after zero-Lua-API proof), passes
      notify_lua = 0 to original so zero Lua re-entry occurs inside IR_CALLXS.
   2. On normal (non-Direct-Bridge) wakes, lazily pins read-only GC pointers once
      per lua_State and fast-skips proven no-op OnPhysicsWake calls (Opt 20A). */
/* Only initialize the cache when the matching LuaJIT2 VM is at rest
   or in a regular Lua/C call. Never enter Lua from a trace, the recorder,
   GC, an exit handler, or a different coroutine. The read-only lookup below
   can still use a previously validated cache. */
static inline int fl_wake_init_allowed(lua_State *L)
{
  const global_State *g = G(L);
  const int32_t state = g->vmstate;
  if (tvref(g->jit_base) != NULL) return 0;
  if (state != ~LJ_VMST_C && state != ~LJ_VMST_INTERP) return 0;
  return gcref(g->cur_L) == NULL || gcref(g->cur_L) == obj2gco(L);
}

static void sj_srv_phys_update_active_hook(void *comp, uint8_t notify_lua)
{
  const uint8_t *p = (const uint8_t *)comp;
  const uint8_t *body;
  int in_bullet, want;
  /* core.vm can replace the state, and may create a transient map generator.
     The native engine must handle unrelated states and other threads itself. */
  if (!fl_owner || (fl_abi!=1 && fl_abi!=2) || GetCurrentThreadId()!=fl_owner_thread) {
    g_orig_srv_phys_update_active(comp,notify_lua);
    return;
  }
#if !LJ_HASGCARENA && !defined(FL_UNIT)
  if (fl_abi==2) {
    (void)fl_arena_entry(14,comp,NULL,notify_lua);
    return;
  }
#endif

  if (!p) {
    g_orig_srv_phys_update_active(comp, notify_lua);
    return;
  }
  body = *(const uint8_t *const *)(p + FL_PH_BODY);
  if (!body)
    return;

  in_bullet = (*(void *const *)(body + 0xc8) != NULL);
  want      = sj_srv_phys_should_be_active(p);

  if (want) {
    if (in_bullet)
      return;
    if (notify_lua) {
      if (g_srv_phys_suppress_wake_lua) {
        notify_lua = 0u;
      } else if (!g_srv_phys_in_direct_bridge) {
        const uint8_t *ent = *(const uint8_t *const *)(p + 0x18);
        if (ent) {
          const uint8_t *sim = *(const uint8_t *const *)(ent + 0xf0);
          lua_State *L = sim ? *(lua_State *const *)(sim + 0xb0) : NULL;
          if (L && L==fl_owner) {
            uint32_t guid = *(const uint32_t *)(ent + 0x08);
            if (fl_wake_init_allowed(L))
              sj_srv_pw_ro_try_init(L, guid);
            if (sj_srv_phys_can_skip_wake_readonly(p))
              notify_lua = 0u;
          }
        }
      }
    }
    g_orig_srv_phys_update_active(comp, notify_lua);
  } else {
    if (!in_bullet)
      return;
    g_orig_srv_phys_update_active(comp, notify_lua);
  }
}

static int sj_srv_install_phys_update_active(void)
{
#if FL_GAME_BUILD == 765779
  /* Exact 23B prologue of cPhysicsComponent::UpdateActiveState (srv 0x09a040 /
     cli 0x0a5850): mov [rsp+8],rbx (5B); push rdi; sub rsp,0x20; mov rdi,rcx;
     mov rcx,[rcx+0x78]; movzx ebx,dl; test rcx,rcx. Stolen prefix = 5B (0 RIP-rel). */
  static const uint8_t sig_phys_upd_act[23] = {
#else
  /* The first instruction saves RBX. Verify the extended body pointer load and NULL check as well. */
  static const uint8_t sig_phys_upd_act[26] = {
#endif
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
#if FL_GAME_BUILD == 765779
    0xec, 0x20, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x49,
    0x78, 0x0f, 0xb6, 0xda, 0x48, 0x85, 0xc9
#else
    0xec, 0x20, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x89,
    0xb8, 0x00, 0x00, 0x00, 0x0f, 0xb6, 0xda, 0x48,
    0x85, 0xc9
#endif
  };
  uintptr_t orig_upd = 0;

  if (!sj_srv_install_detour(g_srv_rvas->bullet.phys_update_active,
                             sig_phys_upd_act, sizeof(sig_phys_upd_act), 5,
                             (uintptr_t)sj_srv_phys_update_active_hook,
                             &orig_upd, "cPhys::UpdateActiveState")) {
    return 0;
  }
  g_orig_srv_phys_update_active = (sj_srv_phys_upd_act_fn)orig_upd;
  g_srv_phys_update_active_hooked = 1;
  return 1;
}

SJ_SRV_API int sj_srv_dir_setpos_is_leaf_safe(int ent_registered, int em_sleep_on,
                                              int has_parent, float dx, float dy, float dz,
                                              int has_phys, int phys_in_bullet,
                                              int phys_want_active, int phys_body_flag0)
{
  if (ent_registered && em_sleep_on) {
    float dsq;
    if (has_parent)
      return 0;
    dsq = dx * dx + dy * dy + dz * dz;
    if (!(dsq <= 1.0f))
      return 0; /* > 1.0f or NaN -> could invoke OnEntityWake/OnEntitySleep */
  }
  if (has_phys && phys_in_bullet && !phys_want_active && phys_body_flag0)
    return 0; /* CheckActive -> OnPhysicsSleep */
  return 1;
}

SJ_SRV_API int sj_srv_phys_vel_is_leaf_safe(int has_waker, int waker_enabled)
{
  return (!has_waker || !waker_enabled) ? 1 : 0;
}

static inline int sj_srv_phys_vel_safe(const uint8_t *phys)
{
  const uint8_t *waker = *(const uint8_t *const *)(phys + FL_PH_WAKER);
  return sj_srv_phys_vel_is_leaf_safe(waker != NULL, waker ? (waker[0x50] != 0) : 0);
}

/* Win64 safety checks adapted from StarveJIT v1.1.6 and v1.1.7 (MIT). */
SJ_SRV_API int sj_srv_dir_setpos_is_leaf_safe_v2(int ent_registered, int em_sleep_on,
                                                 int has_parent, int has_platform_children,
                                                 float dx, float dy, float dz,
                                                 int has_phys, int phys_in_bullet,
                                                 int phys_want_active, int phys_body_flag0)
{
  if (has_platform_children)
    return 0; /* UpdateEntityPosition -> platform children OffsetPosition -> OnPhysicsSleep */
  return sj_srv_dir_setpos_is_leaf_safe(ent_registered, em_sleep_on, has_parent,
                                        dx, dy, dz, has_phys, phys_in_bullet,
                                        phys_want_active, phys_body_flag0);
}

static inline int sj_srv_ent_subtree_has_plat_children(const uint8_t *ent)
{
  void *const *cbeg = *(void *const *const *)(ent + 0x88);
  void *const *cend = *(void *const *const *)(ent + 0x90);
  if (cbeg == cend) return 0;
  if (!cbeg || !cend || (uintptr_t)cend < (uintptr_t)cbeg ||
      ((uintptr_t)cend - (uintptr_t)cbeg) % sizeof(void *) != 0)
    return 1;
  while (cbeg != cend) {
    const uint8_t *ch = (const uint8_t *)(*cbeg++);
    if (!ch) continue;
    /* UpdateEntityPosition helper (srv 0x117690 / cli 0x124730) recurses into
       mChildren (+0x88/+0x90) and loops each child's mPlatformChildren (+0xb0/+0xb8). */
    if (*(void *const *)(ch + 0xb0) != *(void *const *)(ch + 0xb8) ||
        *(void *const *)(ch + 0x88) != *(void *const *)(ch + 0x90))
      return 1;
  }
  return 0;
}

static inline int sj_srv_setpos_safe(const uint8_t *tr, const uint8_t *phys,
                                     float nx, float ny, float nz)
{
  const uint8_t *ent = tr ? *(const uint8_t *const *)(tr + 0x18) : NULL;
  const uint8_t *sim, *em;
  int ent_reg = 0, em_sleep = 0, has_parent = 0, has_plat_children = 0;
  float dx = 0.0f, dy = 0.0f, dz = 0.0f;
  int has_phys = 0, in_bullet = 0, want_active = 1, body_flag0 = 0;

  if (fl_transform_has_followers(ent)) return 0;
  /* STARVEJIT-31: UpdateEntityPosition (srv 0x117810 / cli 0x1248b0) -> helper
     (srv 0x117690 / cli 0x124730) loops platform children [ent+0xb0..ent+0xb8]
     even when delta_sq <= 1.0f -> cPhysicsComponent::OffsetPosition ->
     UpdateActiveState -> lua_pcall("OnPhysicsSleep"). */
  if (*(void *const *)(ent + 0xb0) != *(void *const *)(ent + 0xb8))
    return 0;
  ent_reg = (ent[0x1c9] != 0);
  if (ent_reg && sj_srv_ent_subtree_has_plat_children(ent))
    has_plat_children = 1;
  sim = *(const uint8_t *const *)(ent + 0xf0);
  em  = sim ? *(const uint8_t *const *)(sim + 0x78) : NULL;
  em_sleep = em ? (em[0x268] != 0) : 1;
  has_parent = (*(void *const *)(ent + 0xa0) != NULL);
  /* StarveJIT 1.2.4 (MIT), STARVEJIT-63. Detaching a parent can leave
     local and world positions different. The sleep test uses world space. */
  dx = nx - *(const float *)(tr + 0x50);
  dy = ny - *(const float *)(tr + 0x54);
  dz = nz - *(const float *)(tr + 0x58);

  if (phys) {
    const uint8_t *body = *(const uint8_t *const *)(phys + FL_PH_BODY);
    has_phys = 1;
    if (body) {
      in_bullet = (*(void *const *)(body + 0xc8) != NULL);
      body_flag0 = ((body[0xe8] & 1u) != 0);
      want_active = (phys[FL_PH_ACTIVE] != 0) &&
                    ((*(const uint16_t *)(phys + FL_PH_WAKE_COUNT) != 0) ||
                     (ent[0x1c4] == 0) ||
                     (phys[FL_PH_KEEP_ON_SLEEP] != 0)) &&
                    !has_parent;
    }
  }
  return sj_srv_dir_setpos_is_leaf_safe_v2(ent_reg, em_sleep, has_parent,
                                           has_plat_children, dx, dy, dz,
                                           has_phys, in_bullet, want_active, body_flag0);
}

/* v1.1.7 (Verifier #3): Mandatory leaf-C zero-Lua-reentry guard for
   Transform:SetRotation (srv 0x089930 / cli 0x094de0) and SetFacingModel
   (srv 0x08a140 / cli 0x095590 -> SetRotation).
   Three Lua re-entry paths exist inside cTransformComponent::SetRotation:
     1. ent->mPlatformChildren [ent+0xb0..ent+0xb8] non-empty ->
        cPhysicsComponent::OffsetPosition -> UpdateActiveState -> OnPhysicsSleep
     2. ent->mPlatformChildren [ent+0xb0..ent+0xb8] non-empty ->
        cTransformComponent::OffsetPosition -> UpdateEntityPosition -> OnEntityWake/Sleep
     3. ent's cPhysicsComponent (cached at tr+0x28) -> cPhysicsComponent::SetRotation ->
        WakePhysicsWaker (srv 0x09acb0 / cli 0x0a65d0) -> cPhysicsWaker -> OnPhysicsWake
        (only when phys->mWaker [phys+FL_PH_WAKER] != NULL && waker->mEnabled [waker+0x50] != 0).
   Safe entities (empty mPlatformChildren and no enabled cPhysicsWaker) stay on
   the fast Direct-Bridge leaf path with zero FP overhead. */
SJ_SRV_API int sj_srv_dir_setrot_is_leaf_safe(int has_platform_children,
                                              int has_phys,
                                              int phys_vel_safe)
{
  if (has_platform_children)
    return 0;
  if (has_phys && !phys_vel_safe)
    return 0;
  return 1;
}

static inline int sj_srv_setrot_safe(const uint8_t *tr)
{
  const uint8_t *ent = tr ? *(const uint8_t *const *)(tr + 0x18) : NULL;
  const uint8_t *phys;
  int has_plat_children, has_phys, vel_safe;
  if (fl_transform_has_followers(ent)) return 0;
  has_plat_children = (*(void *const *)(ent + 0xb0) != *(void *const *)(ent + 0xb8)) ? 1 : 0;
  phys = *(const uint8_t *const *)(tr + 0x28);
  has_phys = (phys != NULL) ? 1 : 0;
  vel_safe = phys ? sj_srv_phys_vel_safe(phys) : 1;
  return sj_srv_dir_setrot_is_leaf_safe(has_plat_children, has_phys, vel_safe);
}

/* --- Opt 16 shared scalar NetVar apply kernels --- */
SJ_SRV_API int sj_srv_nv_apply_f32(uint8_t *nv, float v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    *(float *)(nv + 0x40) = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (*(float *)(nv + 0x40) != v) {
    *(float *)(nv + 0x40) = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

SJ_SRV_API int sj_srv_nv_apply_u8(uint8_t *nv, uint8_t v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    nv[0x40] = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (nv[0x40] != v) {
    nv[0x40] = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

SJ_SRV_API int sj_srv_nv_apply_u16(uint8_t *nv, uint16_t v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    *(uint16_t *)(nv + 0x40) = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (*(uint16_t *)(nv + 0x40) != v) {
    *(uint16_t *)(nv + 0x40) = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

SJ_SRV_API int sj_srv_nv_apply_u32(uint8_t *nv, uint32_t v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    *(uint32_t *)(nv + 0x40) = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (*(uint32_t *)(nv + 0x40) != v) {
    *(uint32_t *)(nv + 0x40) = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

static inline void sj_srv_nv_mark_dirty(void *nv)
{
  typedef void (*nv_dirty_fn)(void *nv);
  ((nv_dirty_fn)(g_srv_base + g_srv_rvas->nv.mark_dirty))(nv);
}

/* --- Wave 2 Entity leaves (+9 -> 15) --- */
static int32_t sj_srv_dir_ent_show(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_vis))(ent, 1);
  return 0;
}

static int32_t sj_srv_dir_ent_hide(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_vis))(ent, 0);
  return 0;
}

static int32_t sj_srv_dir_ent_set_cansleep(void *proxy, int32_t val)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ent[0x1c6] = (val && ent[0x1cb] != 0) ? 1 : 0;
  return 0;
}

static int32_t sj_srv_dir_ent_set_clickable(void *proxy, int32_t val)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ent[0x1c7] = val ? 1 : 0;
  return 0;
}

static int32_t sj_srv_dir_ent_set_aabb(void *proxy, double hw, double hh)
{
  typedef void (*fn_t)(void *, float, float);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_aabb))(ent, (float)hw, (float)hh);
  return 0;
}

static int32_t sj_srv_dir_ent_set_prefab(void *proxy, const char *s)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent && s) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_prefab))(ent, s);
  return 0;
}

static int32_t sj_srv_dir_ent_set_pristine(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_pristine))(ent);
  return 0;
}

static int32_t sj_srv_dir_ent_add_tag(void *proxy, const char *s)
{
  typedef void (*hs_fn)(SjMsvcHashedString *, const char *);
  typedef void (*add_fn)(void *, const SjMsvcHashedString *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent && s) {
    SjMsvcHashedString hs;
    hs.hash = 0;
    hs.pad04 = 0;
    hs.debug_str = *(const char *const *)(g_srv_base + g_srv_rvas->direct.g_empty_debug_str);
    ((hs_fn)(g_srv_base + g_srv_rvas->direct.fn_hs_intern))(&hs, s);
    ((add_fn)(g_srv_base + g_srv_rvas->direct.fn_ent_add_tag))(ent, &hs);
  }
  return 0;
}

static int32_t sj_srv_dir_ent_remove_tag(void *proxy, uint32_t hash)
{
  typedef void (*rem_fn)(void *, const SjMsvcHashedString *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) {
    SjMsvcHashedString hs = { hash, 0, NULL };
    ((rem_fn)(g_srv_base + g_srv_rvas->direct.fn_ent_remove_tag))(ent, &hs);
  }
  return 0;
}

/* --- Wave 2 Transform leaves (+11 -> 16) --- */
static int32_t sj_srv_dir_tr_set_pos(void *proxy, double x, double y, double z)
{
  typedef void (*p_setpos_fn)(void *, const float[3], uint8_t);
  typedef void (*t_setpos_fn)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *phys;
  float pos[3];
  if (!comp) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  if (!isfinite(pos[0]) || !isfinite(pos[1]) || !isfinite(pos[2]))
    return -1; /* let stock log NaN/Inf warning */
  phys = *(uint8_t **)(comp + 0x28);
  if (!sj_srv_setpos_safe(comp, phys, pos[0], pos[1], pos[2]))
    return -1; /* Opt 64A: potential Lua wake/sleep callback -> deopt */
  if (phys)
    ((p_setpos_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_set_pos))(phys, pos, 1);
  else
    ((t_setpos_fn)(g_srv_base + g_srv_rvas->direct.fn_tr_set_pos))(comp, pos);
  return 0;
}

static int32_t sj_srv_dir_tr_set_rot(void *proxy, double deg)
{
  typedef void (*fn_t)(void *, float, uint8_t, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  if (!sj_srv_setrot_safe(comp))
    return -1; /* v1.1.7: platform children or enabled cPhysicsWaker -> deopt */
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_rot))(comp, (float)deg, 1, 1);
  return 0;
}

static int32_t sj_srv_dir_tr_set_scale(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float s[3];
  if (!comp || fl_transform_has_followers(*(const uint8_t *const *)(comp + 0x18)))
    return -1;
  s[0] = (float)x; s[1] = (float)y; s[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_scale))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_tr_get_facing(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int32_t *)(comp + 0x190));
  return 1;
}

static int32_t sj_srv_dir_tr_get_facing_rot(void *proxy, double *out)
{
  typedef int32_t (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_get_facingrot))(comp);
  return 1;
}

static int32_t sj_srv_dir_tr_set_facing_model(void *proxy, int32_t mode)
{
  typedef void (*fn_t)(void *, int32_t, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  /* Exact match to cTransformComponent::SetFacingModel (srv 0x08a140 / cli 0x095590):
     when is_override == 0 and mFacingModel (+0x194) == mode, it returns immediately. */
  if (*(const int32_t *)(comp + 0x194) == mode)
    return 0;
  if (!sj_srv_setrot_safe(comp))
    return -1; /* SetFacingModel calls SetRotation -> platform children / cPhysicsWaker */
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_facingmodel))(comp, mode, 0);
  return 0;
}
static int32_t sj_srv_dir_tr_set_nofaced(void *p)    { return sj_srv_dir_tr_set_facing_model(p, 4); }
static int32_t sj_srv_dir_tr_set_twofaced(void *p)   { return sj_srv_dir_tr_set_facing_model(p, 0); }
static int32_t sj_srv_dir_tr_set_fourfaced(void *p)  { return sj_srv_dir_tr_set_facing_model(p, 1); }
static int32_t sj_srv_dir_tr_set_sixfaced(void *p)   { return sj_srv_dir_tr_set_facing_model(p, 2); }
static int32_t sj_srv_dir_tr_set_eightfaced(void *p) { return sj_srv_dir_tr_set_facing_model(p, 3); }

static int32_t sj_srv_dir_tr_clr_hist(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_clr_hist))(comp);
  return 0;
}

/* --- Wave 2 Physics leaves (+24 -> 32) --- */
static int32_t sj_srv_dir_phys_get_height(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + FL_PH_HEIGHT));
  return 1;
}

static int32_t sj_srv_dir_phys_set_mvel(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_mvel))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_phys_set_mvelovr(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_mvelovr))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_phys_clr_mvelovr(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_clr_mvelovr))(comp);
  return 0;
}

static int32_t sj_srv_dir_phys_set_vel(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_vel))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_phys_stop(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_stop))(comp);
  return 0;
}

static int32_t sj_srv_dir_phys_set_damping(void *proxy, double d)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_damp))(comp, (float)d);
  return 0;
}

static int32_t sj_srv_dir_phys_teleport(void *proxy, double x, double y, double z)
{
  typedef void (*setpos_fn)(void *, const float[3], uint8_t);
  typedef void (*clrh_fn)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *tr;
  float pos[3];
  if (!comp) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  if (!isfinite(pos[0]) || !isfinite(pos[1]) || !isfinite(pos[2]))
    return -1; /* Opt 64A: let stock handle NaN/Inf safely */
  tr = *(uint8_t **)(comp + FL_PH_TRANSFORM);
  if (!sj_srv_setpos_safe(tr, comp, pos[0], pos[1], pos[2]))
    return -1; /* Opt 64A */
  ((setpos_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_set_pos))(comp, pos, 1);
  ((clrh_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_clr_hist))(comp);
  return 0;
}

static int32_t sj_srv_dir_phys_set_cmask1(void *proxy, int32_t m)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(comp, (uint16_t)m);
  return 0;
}

static int32_t sj_srv_dir_phys_coll_with(void *proxy, int32_t m)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(
      comp, (uint16_t)(*(const uint16_t *)(comp + FL_PH_MASK) | (uint16_t)m));
  return 0;
}

static int32_t sj_srv_dir_phys_clr_collwith(void *proxy, int32_t m)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(
      comp, (uint16_t)(*(const uint16_t *)(comp + FL_PH_MASK) & (uint16_t)(~m)));
  return 0;
}

static int32_t sj_srv_dir_phys_clr_cmask(void *proxy)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(comp, 0);
  return 0;
}

static int32_t sj_srv_dir_phys_set_cgroup(void *proxy, int32_t g)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cgroup))(comp, (uint16_t)g);
  return 0;
}

static int32_t sj_srv_dir_phys_set_mass(void *proxy, double m)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_mass))(comp, (float)m);
  return 0;
}

static int32_t sj_srv_dir_phys_set_tmass0(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_tmass0))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_phys_set_collides(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_collides))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_phys_set_active(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t en = b ? 1u : 0u;
  int has_body, in_world, want_after, act;
  if (!comp) return -1;
  if (comp[FL_PH_ACTIVE] == en)
    return 0; /* Exact match to SetActive +0x04: unchanged active flag is a no-op! */
  has_body = (*(void *const *)(comp + FL_PH_BODY) != NULL);
  if (!has_body) {
    ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_active))(comp, en);
    return 0;
  }
  if (!g_srv_phys_update_active_hooked)
    return -1;
  in_world = sj_srv_phys_is_in_world_now(comp);
  /* Predict want_after without mutating comp[FL_PH_ACTIVE] permanently. */
  {
    uint8_t saved = comp[FL_PH_ACTIVE];
    comp[FL_PH_ACTIVE] = en;
    want_after = sj_srv_phys_should_be_active(comp);
    comp[FL_PH_ACTIVE] = saved;
  }
  act = sj_srv_phys_direct_action_decide(1, in_world, want_after, 1,
                                         (want_after && !in_world)
                                             ? sj_srv_phys_can_skip_wake_readonly(comp)
                                             : 0);
  if (act < 0)
    return -1;
  g_srv_phys_in_direct_bridge = 1;
  if (act == 1) g_srv_phys_suppress_wake_lua = 1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_active))(comp, en);
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  return 0;
}

static int32_t sj_srv_dir_phys_set_dontrem(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t en = b ? 1u : 0u;
  int has_body, in_world, want_after, act;
  if (!comp) return -1;
  has_body = (*(void *const *)(comp + FL_PH_BODY) != NULL);
  if (!has_body) {
    ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_dontrem))(comp, en);
    return 0;
  }
  if (!g_srv_phys_update_active_hooked)
    return -1;
  in_world = sj_srv_phys_is_in_world_now(comp);
  {
    uint8_t saved = comp[FL_PH_KEEP_ON_SLEEP];
    comp[FL_PH_KEEP_ON_SLEEP] = en;
    want_after = sj_srv_phys_should_be_active(comp);
    comp[FL_PH_KEEP_ON_SLEEP] = saved;
  }
  act = sj_srv_phys_direct_action_decide(1, in_world, want_after, 1,
                                         (want_after && !in_world)
                                             ? sj_srv_phys_can_skip_wake_readonly(comp)
                                             : 0);
  if (act < 0)
    return -1;
  g_srv_phys_in_direct_bridge = 1;
  if (act == 1) g_srv_phys_suppress_wake_lua = 1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_dontrem))(comp, en);
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  return 0;
}

static int32_t sj_srv_dir_phys_set_frict(void *proxy, double f)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_frict))(comp, (float)f);
  return 0;
}

static int32_t sj_srv_dir_phys_set_restit(void *proxy, double r)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_restit))(comp, (float)r);
  return 0;
}

static int32_t sj_srv_dir_phys_clr_hist(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_clr_hist))(comp);
  return 0;
}

/* Opt 64A / Opt 61B: Guarded Direct-Bridge for Physics::SetSphere/SetCapsule/
   SetCylinder (cPhysicsComponent::SetShape). Transitive disassembly proof on
   both Build 768513 Win64 EXEs: UpdateActiveState (srv 0x09a040 / cli 0x0a5850)
   is the ONLY Lua-reaching callee. Prove zero Lua re-entry BEFORE calling
   SetShape and suppress notify_lua only when OnPhysicsWake is proven a no-op! */
static int32_t sj_srv_dir_phys_set_shape_guarded(void *proxy, int32_t shape_type,
                                                 double r, double h)
{
  typedef void (*fn_t)(void *, int32_t, float, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *old_body;
  int notify_lua, want_after, act;
  if (!g_srv_phys_update_active_hooked || !fl_shape_eligible(comp, shape_type, r, h))
    return -1;
  old_body = *(const uint8_t *const *)(comp + FL_PH_BODY);
  /* Exact match to SetShape (+0x163..+0x181):
     notify_lua = (old_body == NULL || old_body->m_broadphaseHandle != NULL). */
  notify_lua = (!old_body || *(void *const *)(old_body + 0xc8) != NULL) ? 1 : 0;
  want_after = sj_srv_phys_should_be_active(comp);
  /* Newly created btRigidBody has m_broadphaseHandle == NULL (in_world == 0). */
  act = sj_srv_phys_direct_action_decide(1, 0, want_after, notify_lua,
                                         (want_after && notify_lua)
                                             ? sj_srv_phys_can_skip_wake_readonly(comp)
                                             : 0);
  if (act < 0)
    return -1;
  g_srv_phys_in_direct_bridge = 1;
  if (act == 1) g_srv_phys_suppress_wake_lua = 1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_shape))(
      comp, shape_type, (float)r, (float)h);
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  return 0;
}

static int32_t sj_srv_dir_phys_set_sphere(void *proxy, double r)
{
  return sj_srv_dir_phys_set_shape_guarded(proxy, 2, r, 0.0);
}

static int32_t sj_srv_dir_phys_set_capsule(void *proxy, double r, double h)
{
  return sj_srv_dir_phys_set_shape_guarded(proxy, 1, r, h);
}

static int32_t sj_srv_dir_phys_set_cylinder(void *proxy, double r, double h)
{
  return sj_srv_dir_phys_set_shape_guarded(proxy, 3, r, h);
}

/* --- Wave 2/4 AnimState leaves --- */
static int32_t sj_srv_dir_anim_play_r26(void *proxy, const char *anim, int32_t loop)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { 0, 0, NULL };
  if (!comp) return -1;
  hs.hash = sj_srv_strptr_klei_hash(anim);
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_play))(comp, &hs, loop ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_push2(void *proxy, uint32_t hash, int32_t loop)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_push))(comp, &hs, loop ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_build(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_build))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_build_has_sym(void *proxy, uint32_t hash)
{
  typedef uint8_t (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_buildhassym))(comp, &hs) ? 1 : 0;
}

static int32_t sj_srv_dir_anim_set_bank(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bank))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_set_bank_play(void *proxy, uint32_t bank_h, uint32_t anim_h)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, const SjMsvcHashedString *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hb = { bank_h, 0, NULL };
  SjMsvcHashedString ha = { anim_h, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bankplay))(comp, &hb, &ha, 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_layer(void *proxy, int32_t layer)
{
  typedef void (*fn_t)(void *, int32_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_layer))(comp, layer);
  return 0;
}

static int32_t sj_srv_dir_anim_get_layer(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *anim;
  if (!comp) return -1;
  anim = *(uint8_t **)(comp + 0xf0);
  if (!anim) return -1;
  out[0] = (double)(*(const int32_t *)(anim + 0x4c));
  return 1;
}

static int32_t sj_srv_dir_anim_set_scale(void *proxy, double sx, double sy)
{
  typedef void (*fn_t)(void *, const float[2]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float s[2];
  if (!comp) return -1;
  s[0] = (float)sx; s[1] = (float)sy;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_scale))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_anim_set_dtest(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dtest))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_dwrite(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dwrite))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_dbias(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dbias))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_hide(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_hide))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_show(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_show))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_hide_sym(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_hide_sym))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_show_sym(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_show_sym))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_pause(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_paused))(comp, 1);
  return 0;
}

static int32_t sj_srv_dir_anim_resume(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_paused))(comp, 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_pct(void *proxy, uint32_t hash, double pct)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_pct))(comp, &hs, (float)pct);
  return 0;
}

static int32_t sj_srv_dir_anim_set_hue(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_hue))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_sat(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_sat))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_bri(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bri))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_time(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_time))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_frame(void *proxy, int32_t f)
{
  typedef void (*fn_t)(void *, int32_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_frame))(comp, f);
  return 0;
}

static int32_t sj_srv_dir_anim_clr_allsym(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_clr_allsym))(comp);
  return 0;
}

static int32_t sj_srv_dir_anim_clr_sym(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_clr_sym))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_set_finoff(void *proxy, int32_t v)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  if (v > 7) v = 7;
  if (v < -7) v = -7;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_finoff))(comp, (uint8_t)(int8_t)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_sortord(void *proxy, int32_t v)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  if (v > 3) v = 3;
  if (v < -3) v = -3;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_sortord))(comp, (uint8_t)(int8_t)v);
  return 0;
}

static int32_t sj_srv_dir_anim_get_sortord(void *proxy, double *out)
{
  typedef int8_t (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *anim;
  void *const *vtbl;
  if (!comp) return -1;
  anim = *(uint8_t **)(comp + 0xf0);
  if (!anim) return -1;
  vtbl = *(void *const *const *)anim;
  out[0] = (double)((fn_t)vtbl[2])(anim); /* +0x10 */
  return 1;
}

static int32_t sj_srv_dir_anim_set_orient1(void *proxy, int32_t o)
{
  typedef void (*fn_t)(void *, int32_t, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_orient))(comp, o, 0.0f);
  return 0;
}

static int32_t sj_srv_dir_anim_clr_bloom(void *proxy)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bloom))(comp, NULL);
  return 0;
}

static int32_t sj_srv_dir_anim_set_bloom(void *proxy, const char *s)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !s) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bloom))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_anim_set_haunted(void *proxy, int32_t b)
{
  /* Build 768513 cAnimStateComponent::SetHaunted (srv 0x091820 / cli 0x09cbd0)
     takes float in xmm1 (1.0f / 0.0f), NOT uint8_t in edx (Verifier #3 Check A). */
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_haunted))(comp, b ? 1.0f : 0.0f);
  return 0;
}

static int32_t sj_srv_dir_anim_set_lightovr(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_lightovr))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_floatp(void *proxy, double a, double b, double c)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp) return -1;
  v[0] = (float)a; v[1] = (float)b; v[2] = (float)c;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_floatp))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_anim_use_ptfilt(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_use_ptfilt))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_get_curhash(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const uint32_t *)(comp + 0x30));
  return 1;
}

static int32_t sj_srv_dir_anim_get_bankhash(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const uint32_t *)(comp + 0x40));
  return 1;
}

static int32_t sj_srv_dir_anim_make_fdirty(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_make_fdirty))(comp);
  return 0;
}

/* --- Wave 2 Network (+1), Map (+1), Sim (+3), NetworkProxy (9) leaves --- */
static int32_t sj_srv_dir_net_get_age(void *proxy, double *out)
{
  typedef uint8_t *(*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *cli;
  if (!comp) return -1;
  cli = ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_net_get_client))(comp);
  out[0] = cli ? (double)(*(const uint16_t *)(cli + 0x246)) : 0.0;
  return 1;
}

static double sj_srv_dir_map_get_tile_xy(void *proxy, int32_t tx, int32_t ty)
{
  typedef uint16_t (*fn_t)(void *, int32_t, int32_t);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return 0.0;
  return (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_get_tile_xy))(comp, tx, ty);
}

static int32_t sj_srv_dir_sim_get_statick(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const uint32_t *)(sim + 0xa0));
  return 1;
}

static int32_t sj_srv_dir_sim_get_timescale(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const float *)(sim + 0x44));
  return 1;
}

static int32_t sj_srv_dir_sim_get_ambcol(void *proxy, double *out3)
{
  uint8_t *sim = *(uint8_t **)proxy;
  uint32_t rgba;
  if (!sim) return -1;
  rgba = *(const uint32_t *)(sim + 0x1cc);
  out3[0] = (double)(rgba & 0xffu);
  out3[1] = (double)((rgba >> 8) & 0xffu);
  out3[2] = (double)((rgba >> 16) & 0xffu);
  return 0;
}

static int32_t sj_srv_dir_np_is_server(void *proxy)
{
  const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  (void)proxy;
  return (nm && nm[0x309] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_is_client(void *proxy)
{
  const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  (void)proxy;
  return (nm && nm[0x308] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_const_true(void *proxy)
{
  (void)proxy;
  return 1;
}

static int32_t sj_srv_dir_np_const_false(void *proxy)
{
  (void)proxy;
  return 0;
}

static int32_t sj_srv_dir_np_client_is_hosting(void *proxy)
{
  const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  (void)proxy;
  return (nm && *(void *const *)(nm + g_srv_rvas->np_is_hosting_off) != NULL) ? 1 : 0;
}

static inline const uint8_t *sj_srv_netmgr_listing(void)
{
  typedef const uint8_t *(*fn_t)(const void *);
  const void *nm = *(void *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  if (!nm) return NULL;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_netmgr_listing))(nm);
}

static int32_t sj_srv_dir_np_get_pvp(void *proxy)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  return (lst && lst[0x2de] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_get_srvded(void *proxy)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  return (lst && lst[0x2dc] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_get_srvclihost(void *proxy)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  return (lst && lst[0x2dd] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_get_maxplayers(void *proxy, double *out)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  if (!lst) return -1;
  out[0] = (double)(*(const uint16_t *)(lst + 0x262));
  return 1;
}

/* --- Light (10), LightWatcher (4), DynamicShadow (2), MiniMapEntity (3), SoundEmitter (6), Follower (3) --- */
static int32_t sj_srv_dir_light_enable(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_light_enable))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_light_is_enabled(void *proxy)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return (comp[0x34] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_light_set_rad(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_light_set_rad))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_light_get_rad(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + 0x2c));
  return 1;
}

static int32_t sj_srv_dir_light_set_falloff(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_light_set_falloff))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_light_get_falloff(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + 0x24));
  return 1;
}

static int32_t sj_srv_dir_light_set_intens(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_light_set_intens))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_light_get_intens(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + 0x28));
  return 1;
}

static int32_t sj_srv_dir_light_set_colour(void *proxy, double r, double g, double b)
{
  typedef void (*col_ctor_fn)(uint32_t *, float, float, float, float);
  typedef void (*setcol_fn)(void *, const uint32_t *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint32_t col = 0;
  if (!comp) return -1;
  ((col_ctor_fn)(g_srv_base + g_srv_rvas->direct.fn_color4_ctor))(&col, (float)r, (float)g, (float)b, 1.0f);
  ((setcol_fn)(g_srv_base + g_srv_rvas->direct.fn_light_set_colour))(comp, &col);
  return 0;
}

static int32_t sj_srv_dir_light_en_climod(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_light_en_climod))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_lw_is_in_light(void *proxy)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return (comp[0x20] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_lw_time_in_light(void *proxy, double *out)
{
  typedef float (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_lw_time_in_light))(comp);
  return 1;
}

static int32_t sj_srv_dir_lw_time_in_dark(void *proxy, double *out)
{
  typedef float (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_lw_time_in_dark))(comp);
  return 1;
}

static int32_t sj_srv_dir_ds_set_size(void *proxy, double w, double h)
{
  typedef void (*fn_t)(void *, float, float);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ds_set_size))(comp, (float)w, (float)h);
  return 0;
}

static int32_t sj_srv_dir_ds_enable(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ds_enable))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_mm_set_icon(void *proxy, const char *s)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !s) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_mm_set_icon))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_mm_set_prio(void *proxy, int32_t p)
{
  typedef void (*fn_t)(void *, int32_t);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_mm_set_prio))(comp, p);
  return 0;
}

static int32_t sj_srv_dir_mm_set_enabled(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_mm_set_enabled))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_snd_kill(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_snd_kill))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_snd_killall(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_snd_killall))(comp);
  return 0;
}

static int32_t sj_srv_dir_snd_play_r27(void *proxy, const char *ev_str,
                                       const char *name_str)
{
  typedef void (*fn1_t)(void *, const char *, const void *, float, uint8_t);
  typedef void (*fn2_t)(void *, const SjMsvcHashedString *, const char *, float, uint8_t);
  typedef void (*hs_ctor_t)(SjMsvcHashedString *, const char *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !ev_str) return -1;
  if (!name_str || name_str[0] == '\0') {
    ((fn1_t)(g_srv_base + g_srv_rvas->direct.fn_snd_play1))(comp, ev_str, NULL, 1.0f, 0u);
  } else {
    SjMsvcHashedString hs = { 0, 0, NULL };
    ((hs_ctor_t)(g_srv_base + g_srv_rvas->direct.fn_hs_ctor))(&hs, name_str);
    ((fn2_t)(g_srv_base + g_srv_rvas->direct.fn_snd_play2))(comp, &hs, ev_str, 1.0f, 0u);
  }
  return 0;
}

static int32_t sj_srv_dir_snd_set_vol(void *proxy, uint32_t hash, double vol)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_snd_set_vol))(comp, &hs, (float)vol);
  return 0;
}

static int32_t sj_srv_dir_snd_playing(void *proxy, uint32_t hash)
{
  typedef uint8_t (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_snd_playing))(comp, &hs) ? 1 : 0;
}

static int32_t sj_srv_dir_snd_set_mute(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_snd_set_mute))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_fol_set_offset(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_fol_set_offset))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_fol_stop(void *proxy)
{
  /* STARVEJIT-N: Klei Follower:StopFollowing (srv 0x060d90 / cli 0x06bb80)
     invokes cFollowerComponent::FollowSymbol (srv 0x0aa4b0 / cli 0x0b5b20)
     with all 7 arguments: (comp, 0u, &empty_hs, Vector3::ZERO, 0u, 0u, 0u).
     empty_hs uses static "" so comp+0x28 never holds a dangling pointer. */
  typedef void (*fn_t)(void *, uint32_t, const SjMsvcHashedString *,
                       const float[3], uint8_t, uint8_t, uint16_t);
  static const SjMsvcHashedString empty_hs = { 0u, 0u, "" };
  static const float zero_vec3[3] = { 0.0f, 0.0f, 0.0f };
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_fol_stop))(
      comp, 0u, &empty_hs, zero_vec3, 0u, 0u, 0u);
  return 0;
}

static int32_t sj_srv_dir_fol_is_following(void *proxy)
{
  typedef uint8_t (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_fol_is_following))(comp) ? 1 : 0;
}

/* --- Scalar NetVar Direct-Bridge leaves (10 classes x 3 = 30) --- */
SJ_SRV_API int32_t sj_srv_dir_nv_float_val(void *nv, double *out)
{
  out[0] = (double)(*(const float *)((const uint8_t *)nv + 0x40));
  return 1;
}
static int32_t sj_srv_dir_nv_float_set(void *nv, double v)
{
  if (sj_srv_nv_apply_f32((uint8_t *)nv, (float)v, 0))
    sj_srv_nv_mark_dirty(nv);
  return 0;
}
static int32_t sj_srv_dir_nv_float_set_local(void *nv, double v)
{
  sj_srv_nv_apply_f32((uint8_t *)nv, (float)v, 1);
  return 0;
}

SJ_SRV_API int32_t sj_srv_dir_nv_u8_val(void *nv, double *out)
{
  out[0] = (double)(*((const uint8_t *)nv + 0x40));
  return 1;
}
static int32_t sj_srv_dir_nv_u8_set(void *nv, int32_t v)
{
  if (sj_srv_nv_apply_u8((uint8_t *)nv, (uint8_t)v, 0))
    sj_srv_nv_mark_dirty(nv);
  return 0;
}
static int32_t sj_srv_dir_nv_u8_set_local(void *nv, int32_t v)
{
  sj_srv_nv_apply_u8((uint8_t *)nv, (uint8_t)v, 1);
  return 0;
}

static int32_t sj_srv_dir_nv_s16_val(void *nv, double *out)
{
  out[0] = (double)(*(const int16_t *)((const uint8_t *)nv + 0x40));
  return 1;
}
static int32_t sj_srv_dir_nv_u16_val(void *nv, double *out)
{
  out[0] = (double)(*(const uint16_t *)((const uint8_t *)nv + 0x40));
  return 1;
}
static int32_t sj_srv_dir_nv_u16_set(void *nv, int32_t v)
{
  if (sj_srv_nv_apply_u16((uint8_t *)nv, (uint16_t)v, 0))
    sj_srv_nv_mark_dirty(nv);
  return 0;
}
static int32_t sj_srv_dir_nv_u16_set_local(void *nv, int32_t v)
{
  sj_srv_nv_apply_u16((uint8_t *)nv, (uint16_t)v, 1);
  return 0;
}

static int32_t sj_srv_dir_nv_s32_val(void *nv, double *out)
{
  out[0] = (double)(*(const int32_t *)((const uint8_t *)nv + 0x40));
  return 1;
}
static int32_t sj_srv_dir_nv_u32_val(void *nv, double *out)
{
  out[0] = (double)(*(const uint32_t *)((const uint8_t *)nv + 0x40));
  return 1;
}
static int32_t sj_srv_dir_nv_u32_set(void *nv, double v)
{
  uint32_t u = (uint32_t)(int64_t)v;
  if (sj_srv_nv_apply_u32((uint8_t *)nv, u, 0))
    sj_srv_nv_mark_dirty(nv);
  return 0;
}
static int32_t sj_srv_dir_nv_u32_set_local(void *nv, double v)
{
  uint32_t u = (uint32_t)(int64_t)v;
  sj_srv_nv_apply_u32((uint8_t *)nv, u, 1);
  return 0;
}

SJ_SRV_API int32_t sj_srv_dir_nv_bool_val(void *nv)
{
  return (*((const uint8_t *)nv + 0x40) != 0) ? 1 : 0;
}
static int32_t sj_srv_dir_nv_bool_set(void *nv, int32_t v)
{
  if (sj_srv_nv_apply_u8((uint8_t *)nv, v ? 1 : 0, 0))
    sj_srv_nv_mark_dirty(nv);
  return 0;
}
static int32_t sj_srv_dir_nv_bool_set_local(void *nv, int32_t v)
{
  sj_srv_nv_apply_u8((uint8_t *)nv, v ? 1 : 0, 1);
  return 0;
}

static int32_t sj_srv_dir_nv_hash_set(void *nv, uint32_t h)
{
  uint8_t *p = (uint8_t *)nv;
  if (*(uint32_t *)(p + 0x40) != h) {
    *(uint32_t *)(p + 0x40) = h;
    *(void **)(p + 0x48) = NULL;
    sj_srv_nv_mark_dirty(nv);
  } else if (p[0x08] & 0x04u) {
    sj_srv_nv_mark_dirty(nv);
  }
  return 0;
}
static int32_t sj_srv_dir_nv_hash_set_local(void *nv, uint32_t h)
{
  uint8_t *p = (uint8_t *)nv;
  uint8_t fl = p[0x08];
  *(uint32_t *)(p + 0x40) = h;
  *(void **)(p + 0x48) = NULL;
  if (fl != 0x0bu)
    p[0x08] = (uint8_t)(fl | 0x0cu);
  return 0;
}

/* Wave 3 Direct-Bridge (+26 verified zero-Lua-reentry C++ leaf wrappers) */
static int32_t sj_srv_dir_lw_set_lthresh(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_lw_set_lthresh))(comp, (float)v);
  return 0;
}
static int32_t sj_srv_dir_lw_set_dthresh(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_lw_set_dthresh))(comp, (float)v);
  return 0;
}
static int32_t sj_srv_dir_lw_set_mthresh(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_lw_set_mthresh))(comp, (float)v);
  return 0;
}
static int32_t sj_srv_dir_light_get_calcrad(void *proxy, double *out)
{
  const uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + 0x20));
  return 1;
}
static int32_t sj_srv_dir_light_get_colour(void *proxy, double *out3)
{
  const uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out3[0] = (double)((float)comp[0x30] / 255.0f);
  out3[1] = (double)((float)comp[0x31] / 255.0f);
  out3[2] = (double)((float)comp[0x32] / 255.0f);
  return 0;
}
static int32_t sj_srv_dir_light_get_dissr(void *proxy)
{
  const uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return 2;
  return (comp[0x35] != 0u) ? 1 : 0;
}
static int32_t sj_srv_dir_light_set_dissr(void *proxy, int32_t b)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t v = (uint8_t)(b ? 1u : 0u);
  if (!comp) return -1;
  /* Exact match 0x038060: if (comp[0x35] != v) { comp[0x38] ^= 0x40; comp[0x35] = v; } */
  if (comp[0x35] != v) {
    comp[0x38] ^= 0x40u;
    comp[0x35] = v;
  }
  return 0;
}
static int32_t sj_srv_dir_mm_set_canucache(void *proxy, int32_t b)
{
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return -1;
  /* Exact match 0x066120 -> 0x038950 */
  comp[0x3e] = (uint8_t)(b ? 1u : 0u);
  return 0;
}
static int32_t sj_srv_dir_mm_set_isproxy(void *proxy, int32_t b)
{
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return -1;
  /* Exact match 0x066150 -> 0x038960 */
  comp[0x3f] = (uint8_t)(b ? 1u : 0u);
  return 0;
}
static int32_t sj_srv_dir_mm_set_alwoutvrs(void *proxy, int32_t b)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t v = (uint8_t)(b ? 1u : 0u);
  if (!comp) return -1;
  /* Exact match 0x066d50 -> 0x038970 */
  if (comp[0x3d] != v) {
    comp[0x3a] |= 0x20u;
    comp[0x3d] = v;
  }
  return 0;
}
static int32_t sj_srv_dir_mm_get_alwoutvrs(void *proxy)
{
  const uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return 2;
  return (comp[0x3d] != 0u) ? 1 : 0;
}
static int32_t sj_srv_dir_snd_overvolmult(void *proxy, double v)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  /* Exact match 0x07cc40 -> 0x08bfa0 (MSVC offset 0x90) */
  *(float *)(comp + 0x90) = (float)v;
  return 0;
}
static int32_t sj_srv_dir_gc_on_creep(void *proxy, double x, double y, double z)
{
  typedef uint8_t (*fn_t)(void *, const float *);
  void *gc = *(void **)((uint8_t *)proxy + 0x08);
  float pos[3];
  if (!gc) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_gc_on_creep))(gc, pos) ? 1 : 0;
}
static int32_t sj_srv_dir_rm_is_on_road(void *proxy, double x, double y, double z)
{
  typedef uint8_t (*fn_t)(void *, const float *);
  void *rm = *(void **)((uint8_t *)proxy + 0x08);
  float pos[3];
  if (!rm) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_rm_is_on_road))(rm, pos) ? 1 : 0;
}
static int32_t sj_srv_dir_pf_has_wall(void *proxy, double x, double y, double z)
{
  typedef void (*w2t_fn)(void *, const float *, int32_t *);
  typedef uint8_t (*hw_fn)(void *, const int32_t *);
  void *pf = *(void **)((uint8_t *)proxy + 0x08);
  float pos[3];
  int32_t tile[2] = {0, 0};
  if (!pf) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  ((w2t_fn)(g_srv_base + g_srv_rvas->proxies.pf_world_to_tile))(pf, pos, tile);
  return ((hw_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_has_wall))(pf, tile) ? 1 : 0;
}
static int32_t sj_srv_dir_pf_get_status(void *proxy, int32_t handle, double *out)
{
  typedef uint8_t (*fn_t)(void *, int32_t, int32_t *);
  void *pf = *(void **)((uint8_t *)proxy + 0x08);
  int32_t st = 2;
  if (!pf) return -1;
  if (!((fn_t)(g_srv_base + g_srv_rvas->direct.fn_pf_get_status))(pf, handle, &st))
    return 0;
  out[0] = (double)st;
  return 1;
}
static int32_t sj_srv_dir_pf_kill_search(void *proxy, int32_t handle)
{
  typedef void (*fn_t)(void *, int32_t);
  void *pf = *(void **)((uint8_t *)proxy + 0x08);
  if (!pf) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_pf_kill_search))(pf, handle);
  return 0;
}
static int32_t sj_srv_dir_map_is_notvalid(void *proxy, double x, double y, double z)
{
  typedef uint8_t (*fn_t)(void *, const float *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float pos[3];
  if (!comp) return 2;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_is_notvalid))(comp, pos) ? 1 : 0;
}
static double sj_srv_dir_map_get_nodeid_pt(void *proxy, double x, double y, double z)
{
  typedef uint16_t (*fn_t)(void *, const float *);
  void *map = *(void **)((uint8_t *)proxy + 0x08);
  float pos[3];
  if (!map) return 0.0;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  return (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_get_nodeid_pt))(map, pos);
}
static double sj_srv_dir_map_get_tilenode(void *proxy, int32_t tx, int32_t ty)
{
  typedef uint16_t (*fn_t)(void *, int32_t, int32_t);
  void *map = *(void **)((uint8_t *)proxy + 0x08);
  if (!map) return 0.0;
  return (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_get_tilenode))(map, tx, ty);
}
static double sj_srv_dir_map_get_island(void *proxy, double x, double y, double z)
{
  (void)proxy; (void)x; (void)y; (void)z;
  return 127.0; /* Exact match 0x06d9f0: lua_pushinteger(L, 0x7f) */
}
static int32_t sj_srv_dir_net_get_uflags(void *proxy, double *out)
{
  typedef const uint8_t *(*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *ct;
  if (!comp) return -1;
  ct = ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_net_get_client))(comp);
  out[0] = ct ? (double)ct[0x244] : 0.0;
  return 1;
}
static int32_t sj_srv_dir_net_is_admin(void *proxy)
{
  typedef const uint8_t *(*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *ct;
  if (!comp) return 2;
  ct = ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_net_get_client))(comp);
  return (ct && ct[0x248] != 0u) ? 1 : 0;
}
static int32_t sj_srv_dir_net_is_consec(void *proxy)
{
  typedef const uint8_t *(*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *ct;
  if (!comp) return 2;
  ct = ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_net_get_client))(comp);
  return (ct && ct[0x350] != 0u) ? 1 : 0;
}
static int32_t sj_srv_dir_net_is_friends(void *proxy)
{
  typedef const uint8_t *(*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *ct;
  if (!comp) return 2;
  ct = ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_net_get_client))(comp);
  return (ct && ct[0x351] != 0u) ? 1 : 0;
}
static int32_t sj_srv_dir_net_is_borrowed(void *proxy)
{
  if (!sj_srv_comp_resolve(proxy)) return 2;
  return 0; /* Exact match 0x080400: lua_pushboolean(L, 0) */
}

/* --- Wave 4 Direct-Bridge leaves (+13 -> 229 total) --- */
static int32_t sj_srv_dir_ent_has_any_tag_r26(void *proxy, const char *s1,
                                              const char *s2, const char *s3)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  const SjMsvcTagSet *ts;
  if (!ent) return 0;
  ts = (const SjMsvcTagSet *)(ent + 0x150);
  if (ts->count == 0u) return 0;
  if (sj_srv_tagset_has_tag(ts->data, ts->count, sj_srv_strptr_klei_hash(s1)))
    return 1;
  if (s2 && sj_srv_tagset_has_tag(ts->data, ts->count, sj_srv_strptr_klei_hash(s2)))
    return 1;
  if (s3 && sj_srv_tagset_has_tag(ts->data, ts->count, sj_srv_strptr_klei_hash(s3)))
    return 1;
  return 0;
}

static int32_t sj_srv_dir_ent_has_all_tags_r26(void *proxy, const char *s1,
                                               const char *s2, const char *s3)
{
  uint8_t *ent;
  const SjMsvcTagSet *ts;
  if (!s2 && s3) return -1; /* sparse nil arg -> safe fallback */
  ent = sj_srv_ent_resolve(proxy);
  if (!ent) return 0;
  ts = (const SjMsvcTagSet *)(ent + 0x150);
  if (ts->count == 0u) return 0;
  if (!sj_srv_tagset_has_tag(ts->data, ts->count, sj_srv_strptr_klei_hash(s1)))
    return 0;
  if (s2 && !sj_srv_tagset_has_tag(ts->data, ts->count, sj_srv_strptr_klei_hash(s2)))
    return 0;
  if (s3 && !sj_srv_tagset_has_tag(ts->data, ts->count, sj_srv_strptr_klei_hash(s3)))
    return 0;
  return 1;
}

static int32_t sj_srv_dir_tr_set_on_platform(void *proxy, int32_t on_plat)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_on_plat))(comp, on_plat ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_phys_is_passable(void *proxy)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1; /* exact match 0x0773a0: invalid returns 0 Lua values */
  return 1;
}

static int32_t sj_srv_dir_phys_check_grid(void *proxy, double dx, double dz)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  (void)dx; (void)dz;
  if (!comp) return -1; /* exact match 0x0773a0 */
  return 1;
}

static int32_t sj_srv_dir_anim_get_inh_sort(void *proxy)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *inner;
  if (!comp) return -1;
  inner = *(const uint8_t *const *)(comp + 0xf0);
  return inner[0x0a] ? 1 : 0;
}

static int32_t sj_srv_dir_anim_set_inh_sort(void *proxy, int32_t v)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *inner;
  if (!comp) return -1;
  inner = *(uint8_t **)(comp + 0xf0);
  inner[0x0a] = v ? 1u : 0u;
  return 0;
}

static int32_t sj_srv_dir_anim_get_hue(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((float)(*(const uint16_t *)(comp + 0xb4)) / 64800.0f);
  return 1;
}

static int32_t sj_srv_dir_anim_get_sat(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((float)(*(const uint16_t *)(comp + 0xb6)) / 255.0f);
  return 1;
}

static int32_t sj_srv_dir_anim_get_bri(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((float)(*(const uint16_t *)(comp + 0xb8)) / 255.0f);
  return 1;
}

static int32_t sj_srv_dir_anim_ovr_shade(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_ovr_shade))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_erosion(void *proxy, double a, double b, double c)
{
  typedef void (*fn_t)(void *, const float *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp) return -1;
  v[0] = (float)a; v[1] = (float)b; v[2] = (float)c;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_erosion))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_hat_off(void *proxy, double x, double y)
{
  typedef void (*fn_t)(void *, const float *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[2];
  if (!comp) return -1;
  v[0] = (float)x; v[1] = (float)y;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_hat_off))(comp, v);
  return 0;
}

/* --- Wave 5 Direct-Bridge pure guard kernels & leaves (+7 -> 236 total) --- */
SJ_SRV_API int sj_srv_ent_retire_is_nonreentrant(const void *netcomp,
                                                 const void *ch_beg,
                                                 const void *ch_end,
                                                 const void *fl_beg,
                                                 const void *fl_end)
{
  if (netcomp != NULL) return 0;
  if (ch_beg != ch_end) return 0;
  if (fl_beg != fl_end) return 0;
  return 1;
}

SJ_SRV_API int sj_srv_setparent_decide(const void *ent, const void *cur_parent,
                                       const void *new_parent, uint8_t pre_flush_flag)
{
  if (!ent || cur_parent == new_parent)
    return 0; /* No-op (zero Lua possible). */
  if (pre_flush_flag == 0u || ent == new_parent)
    return -1; /* May trigger OnEntitySleep/Wake or cycle -> safe bailout. */
  return 1;
}

/* Opt 10 v6 (R29B Opt 72D-1): Post-flush Entity:SetParent safe direct-C++ decision kernel.
   Matches cEntity::SetParent (0x103c60) + cEntityManager::TrySleepEntity (0x10d430):
   - pre-flush (in_pending_add != 0): TrySleepEntity skipped -> zero Lua re-entry.
   - post-flush & in_spatial_hash == 0: TrySleepEntity returns on cmp [rdx+0x1c9],0 -> zero Lua.
   - post-flush & !can_sleep & !is_sleeping & !has_children: stays awake -> zero Lua re-entry. */
SJ_SRV_API int sj_srv_setparent_decide_v2(const void *ent, const void *cur_parent,
                                          const void *new_parent,
                                          uint8_t in_pending_add,
                                          uint8_t in_spatial_hash,
                                          uint8_t can_sleep,
                                          uint8_t is_sleeping,
                                          int has_children)
{
  if (!ent || cur_parent == new_parent)
    return 0;
  if (ent == new_parent)
    return -1;
  if (in_pending_add != 0u)
    return 1;
  if (in_spatial_hash == 0u)
    return 1;
  if (can_sleep == 0u && is_sleeping == 0u && !has_children)
    return 1;
  return -1;
}

SJ_SRV_API int sj_srv_createent_precheck(int has_ents_tab, int ents_has_mt,
                                         uint32_t next_guid, int can_setint,
                                         int has_mt_ref, int has_str_entity)
{
  if (!has_ents_tab || ents_has_mt || !has_mt_ref || !has_str_entity)
    return 0;
  if (next_guid > (uint32_t)INT32_MAX || !can_setint)
    return 0;
  return 1;
}

static int32_t sj_srv_dir_snd_set_param_r27(void *proxy, const char *name_str,
                                            const char *param_str, double val)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, const char *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { 0, 0, NULL };
  if (!comp || !name_str || !param_str) return -1;
  hs.hash = sj_srv_string_hash(name_str);
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_snd_setparam))(comp, &hs, param_str, (float)val);
  return 0;
}

static int32_t sj_srv_dir_anim_set_csbo_r27(void *proxy, const char *s1,
                                            const char *s2, const char *s3)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *,
                       const SjMsvcHashedString *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString h1 = { 0, 0, NULL };
  SjMsvcHashedString h2 = { 0, 0, NULL };
  SjMsvcHashedString h3 = { 0, 0, NULL };
  if (!comp || !s1 || !s2 || !s3) return -1;
  h1.hash = sj_srv_string_hash(s1);
  h2.hash = sj_srv_string_hash(s2);
  h3.hash = sj_srv_string_hash(s3);
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_csbo))(comp, &h1, &h2, &h3);
  return 0;
}

#define SJ_SRV_COMP_TYPEID_PHYSICS_WAKER 0x248c82c7u

/* Verified on Build 768513 Win64 Server (0x101990 / 0x0baf20) & Client
   (0x10e780 / 0x0c57f0): cEntity::GetComponent<cPhysicsWaker>() binary-searches
   mComponents [ent+0x100..ent+0x108) sorted by vtable[+0x30] (slot 6) GetTypeId()
   against cPhysicsWaker::StaticTypeId() == 0x248c82c7u. */
static inline int sj_srv_ent_has_phys_waker(const uint8_t *ent)
{
  typedef uint32_t (*get_tid_fn)(void *);
  void *const *beg = *(void *const *const *)(ent + 0x100);
  void *const *end = *(void *const *const *)(ent + 0x108);
  size_t lo = 0, hi;
  if (beg == end) return 0;
  if (!beg || !end || (uintptr_t)end < (uintptr_t)beg ||
      ((uintptr_t)end - (uintptr_t)beg) % sizeof(void *) != 0)
    return 1;
  hi = ((uintptr_t)end - (uintptr_t)beg) / sizeof(void *);
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    void *c = beg[mid];
    uint32_t tid;
    if (!c || !*(void *const *const *)c || !(*(void *const *const *)c)[6]) return 1;
    tid = ((get_tid_fn)(*(void *const *const *)c)[6])(c);
    if (tid < SJ_SRV_COMP_TYPEID_PHYSICS_WAKER)
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo < (size_t)(end - beg)) {
    void *c = beg[lo];
    if (!c || !*(void *const *const *)c || !(*(void *const *const *)c)[6]) return 1;
    if (((get_tid_fn)(*(void *const *const *)c)[6])(c) == SJ_SRV_COMP_TYPEID_PHYSICS_WAKER)
      return 1;
  }
  return 0;
}

SJ_SRV_API int sj_srv_ent_retire_is_nonreentrant_v2(const void *netcomp,
                                                    const void *ch_beg,
                                                    const void *ch_end,
                                                    const void *fl_beg,
                                                    const void *fl_end,
                                                    int has_phys_waker)
{
  if (has_phys_waker) return 0;
  return sj_srv_ent_retire_is_nonreentrant(netcomp, ch_beg, ch_end, fl_beg, fl_end);
}

/* Opt 10 v7 (STARVEJIT-31): Complete zero-Lua-reentry decision kernel for
   Direct-Bridge Entity:SetParent (cEntity::SetParent srv 0x103c60 / cli 0x110a60).
   Fixes all 4 Lua re-entry misses:
   1. ent+0xc8 != NULL (mPlatform): SetParent calls SetPlatform(NULL) -> CheckEntitySleep -> Lua.
   2. ent+0xb0 != ent+0xb8 (mPlatformChildren): OnParentChanged -> UpdateEntityPosition -> OnPhysicsSleep.
   3. ent[0x20c] is mRetired (NOT in_pending_add): bail when retired != 0.
   4. ent[0x1c9] != 0 (in_spatial_hash): OnParentChanged -> UpdateEntityPosition & TrySleepEntity
      can fire OnEntityWake/OnEntitySleep when em[0x268] != 0, including when can_sleep==0 &&
      is_sleeping==0 if ent->spawn_tick (+0x12c) == sim->current_tick (+0x80) (cEntity::SetSleeping
      srv 0x100a80 / cli 0x10dcf0). */
SJ_SRV_API int sj_srv_setparent_decide_v3(const void *ent,
                                          const void *cur_parent,
                                          const void *new_parent,
                                          uint8_t is_retired,
                                          int has_platform,
                                          int has_platform_children,
                                          uint8_t in_spatial_hash,
                                          int em_sleep_on,
                                          uint8_t can_sleep,
                                          uint8_t is_sleeping,
                                          int has_children,
                                          int same_spawn_tick)
{
  if (!ent || cur_parent == new_parent)
    return 0; /* Exact no-op (zero Lua possible). */
  if (ent == new_parent)
    return -1; /* Cycle -> bail cleanly to stock. */
  if (is_retired != 0u)
    return -1; /* mRetired != 0 still runs SetPlatform / OnParentChanged -> bail. */
  if (has_platform || has_platform_children)
    return -1; /* SetPlatform(NULL) / UpdateEntityPosition platform children -> Lua. */
  if (in_spatial_hash == 0u)
    return 1; /* Not in SpatialHash (incl. all pre-flush entities): TrySleepEntity & UpdateEntityPosition return immediately. */
  if (has_children)
    return -1; /* Subtree recursion in UpdateEntityPosition / TrySleepEntity -> bail. */
  if (!em_sleep_on)
    return 1; /* em->sleep_enabled == 0 & no children/platform children -> zero Lua. */
  if (can_sleep == 0u && is_sleeping == 0u && !same_spawn_tick)
    return 1; /* SleepPred -> SetSleeping(0) early-returns (is_sleeping==0 && spawn_tick!=current_tick). */
  return -1;
}

static int32_t sj_srv_dir_ent_retire_r27(void *proxy)
{
  typedef void (*fn_t)(void *ent);
  uint8_t *ent = fl_retire_target(proxy);
  const uint8_t *sim, *st;
  if (!ent) return 0;
  sim = *(const uint8_t *const *)((const uint8_t *)proxy + 0x08);
  st = sim ? *(const uint8_t *const *)(sim + 0xb8) : NULL;
  if (!st || *(const int32_t *)(st + 0x20) == 2)
    return 0; /* Exact match 0x118c38: state==2 skips cEntity::Retire */
  /* Strict soundness guard: cEntity::Retire (srv 0x101b10 / cli 0x10e900) can
     re-enter Lua via netcomp (+0x1d0), children (+0x88/+0x90), followers
     (+0xd8/+0xe0), or cPhysicsWaker::Disable -> DecWakeCount -> OnPhysicsSleep. */
  if (!sj_srv_ent_retire_is_nonreentrant(
          *(void *const *)(ent + 0x1d0),
          *(void *const *)(ent + 0x88), *(void *const *)(ent + 0x90),
          *(void *const *)(ent + 0xd8), *(void *const *)(ent + 0xe0)) ||
      sj_srv_ent_has_phys_waker(ent))
    return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_retire))(ent);
  return 0;
}

static int32_t sj_srv_dir_ent_set_parent_r28(void *self_proxy, void *parent_proxy)
{
  typedef void (*fn_t)(void *ent, void *parent, uint8_t keep_world);
  uint8_t *ent = sj_srv_ent_resolve(self_proxy);
  uint8_t *parent_ent = NULL;
  const uint8_t *sim, *em;
  int has_platform, has_plat_children, has_children, em_sleep_on, same_spawn_tick, dec;
  if (!ent) return -1;
  if (parent_proxy != NULL) {
    parent_ent = sj_srv_ent_resolve(parent_proxy);
    if (!parent_ent)
      return -1; /* Let the game refresh the parent. */
  }
  sim = *(const uint8_t *const *)(ent + 0xf0);
  em  = sim ? *(const uint8_t *const *)(sim + 0x78) : NULL;
  has_platform      = (*(void *const *)(ent + 0xc8) != NULL) ? 1 : 0;
  has_plat_children = (*(void *const *)(ent + 0xb0) != *(void *const *)(ent + 0xb8)) ? 1 : 0;
  has_children      = (*(void *const *)(ent + 0x88) != *(void *const *)(ent + 0x90)) ? 1 : 0;
  em_sleep_on       = em ? (em[0x268] != 0u) : 1;
  same_spawn_tick   = (!sim || *(const uint32_t *)(ent + 0x12c) == *(const uint32_t *)(sim + 0x80)) ? 1 : 0;
  dec = sj_srv_setparent_decide_v3(ent, *(void *const *)(ent + 0xa0), parent_ent,
                                   ent[0x20c], has_platform, has_plat_children,
                                   ent[0x1c9], em_sleep_on, ent[0x1c6], ent[0x1c4],
                                   has_children, same_spawn_tick);
  if (dec <= 0)
    return dec; /* 0 = no-op, -1 = clean pre-mutation bailout */
  ((fn_t)(g_srv_base + g_srv_rvas->proxies.ent_set_parent_cpp))(ent, parent_ent, 0u);
  return 0;
}

/* --- Wave 6 Direct-Bridge Leaves (+7 verified zero-Lua-reentry -> 243 total) --- */
static int32_t sj_srv_dir_map_get_tile_center_w6(void *proxy, double x,
                                                 double z, double *out)
{
  typedef void (*fn_t)(void *map, const float pos[3], float out_xz[2]);
  uint8_t *map = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3], res[2];
  if (!map) return -1;
  pos[0] = (float)x; pos[1] = 0.0f; pos[2] = (float)z;
  res[0] = 0.0f; res[1] = 0.0f;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_get_tcenter3))(map, pos, res);
  out[0] = (double)res[0];
  out[1] = 0.0;
  out[2] = (double)res[1];
  return 0;
}

static int32_t sj_srv_dir_map_tile_visited_w6(void *proxy, double tx, double ty)
{
  typedef uint8_t (*fn_t)(void *map, int32_t x, int32_t y);
  uint8_t *map = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!map) return 0;
  /* Exact bounds check matching 0x06d8f3..0x06d919: (-1.0 < tx < 2147483647.0). */
  if (!(tx > -1.0 && tx < 2147483647.0 && ty > -1.0 && ty < 2147483647.0))
    return 0;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_tile_visited))(map, (int32_t)tx, (int32_t)ty) ? 1 : 0;
}

static int32_t sj_srv_dir_pf_has_hoppable_w6(void *proxy, double x, double y, double z)
{
  typedef void (*pos2cell_fn)(void *pf, const float pos[3], uint64_t *cell);
  typedef uint8_t (*cell_fn)(void *pf, const uint64_t *cell);
  uint8_t *pf = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  uint64_t cell = 0ULL;
  if (!pf) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  ((pos2cell_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_pos_to_cell))(pf, pos, &cell);
  return ((cell_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_has_hoppable))(pf, &cell) ? 1 : 0;
}

static int32_t sj_srv_dir_pf_add_wall_w6(void *proxy, double x, double y, double z)
{
  typedef void (*pos2cell_fn)(void *pf, const float pos[3], uint64_t *cell);
  typedef void (*wall_fn)(void *pf, const uint64_t *cell);
  uint8_t *pf = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  uint64_t cell = 0ULL;
  if (!pf) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  ((pos2cell_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_pos_to_cell))(pf, pos, &cell);
  ((wall_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_add_wall))(pf, &cell);
  return 0;
}

static int32_t sj_srv_dir_pf_rem_wall_w6(void *proxy, double x, double y, double z)
{
  typedef void (*pos2cell_fn)(void *pf, const float pos[3], uint64_t *cell);
  typedef void (*wall_fn)(void *pf, const uint64_t *cell);
  uint8_t *pf = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  uint64_t cell = 0ULL;
  if (!pf) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  ((pos2cell_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_pos_to_cell))(pf, pos, &cell);
  ((wall_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_rem_wall))(pf, &cell);
  return 0;
}

static int32_t sj_srv_dir_ent_set_selected_w6(void *proxy, int32_t sel)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent)
    ent[0x129] = (sel != 0) ? 1u : 0u;
  return 0;
}

static int32_t sj_srv_dir_ent_can_predict_w6(void *proxy)
{
  typedef uint8_t (*fn_t)(void *ent);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (!ent) return 0;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_can_pred_mvmt))(ent) ? 1 : 0;
}

/* --- Opt 24 (Opt 74E-1): Wave 7 SJ_DRET_NUM2 Map Direct-Bridge Leaves (+2 -> 245 total) --- */
SJ_SRV_API void sj_srv_map_tile_coords_pack(float rx, float rz, double out[2])
{
  out[0] = (double)rx;
  out[1] = (double)rz;
}

SJ_SRV_API void sj_srv_map_tile_xy_pack(int32_t tx, int32_t ty, double out[2])
{
  out[0] = (double)tx;
  out[1] = (double)ty;
}

#if 1 /* pure C result packing */
static int32_t sj_srv_dir_map_get_tile_coords_w7(void *proxy, double x,
                                                 double z, double *out)
{
  /* Win64 MSVC sret ABI: (rcx=map, rdx=out_f2, r8=in_pos3) verified @ 0x06deb8! */
  typedef float *(*map_tcoords_fn)(void *map, float out2[2], const float pos[3]);
  uint8_t *map = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3], res[2];
  if (!map) return -1;
  pos[0] = (float)x; pos[1] = 0.0f; pos[2] = (float)z;
  res[0] = 0.0f; res[1] = 0.0f;
  ((map_tcoords_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_tcoords))(map, res, pos);
  sj_srv_map_tile_coords_pack(res[0], res[1], out);
  return 0;
}

static int32_t sj_srv_dir_map_get_tile_xy_w7(void *proxy, double x,
                                             double z, double *out)
{
  typedef void (*map_txy_fn)(void *map, const float pos[3], int32_t *out_x, int32_t *out_y);
  uint8_t *map = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  int32_t tx = 0, ty = 0;
  if (!map) return -1;
  pos[0] = (float)x; pos[1] = 0.0f; pos[2] = (float)z;
  ((map_txy_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_txy))(map, pos, &tx, &ty);
  sj_srv_map_tile_xy_pack(tx, ty, out);
  return 0;
}
#endif

/* --- Opt 32 (Wave 12): +6 Direct-Bridge Leaves (245 -> 251 total) --- */
SJ_SRV_API void sj_srv_map_size_pack(int32_t w, int32_t h, double out[2])
{
  out[0] = (double)w;
  out[1] = (double)h;
}

static double sj_srv_dir_sim_get_realtime_w8(void *proxy)
{
  typedef int32_t (*clock_fn_t)(void);
  (void)proxy;
  {
    clock_fn_t cfn = *(const clock_fn_t *)(g_srv_base + g_srv_rvas->direct.iat_clock);
    int32_t c = cfn();
    int32_t sec = (int32_t)((float)c / 1000.0f);
    return (double)(sec * 1000);
  }
}

static int32_t sj_srv_dir_phys_clr_local_cmask_w8(void *proxy)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (comp) ((fn_t)(g_srv_base + g_srv_rvas->bullet.phys_set_collides_cpp))(comp, 0xffffu);
  return 0;
}

static int32_t sj_srv_dir_phys_set_local_cmask_w8(void *proxy, int32_t mask)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (comp) ((fn_t)(g_srv_base + g_srv_rvas->bullet.phys_set_collides_cpp))(comp, (uint16_t)mask);
  return 0;
}

#if 1 /* pure C result packing */
static int32_t sj_srv_dir_pf_get_tile_idx_w8(void *proxy, double x,
                                             double z, double *out)
{
  typedef void (*pf_pos2cell_fn)(void *pf, const float pos[3], int32_t out2[2]);
  uint8_t *pf = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  int32_t res[2] = { 0, 0 };
  if (!pf) return -1;
  pos[0] = (float)x; pos[1] = 0.0f; pos[2] = (float)z;
  ((pf_pos2cell_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_pos_to_cell))(pf, pos, res);
  sj_srv_map_tile_xy_pack(res[0], res[1], out);
  return 0;
}

static int32_t sj_srv_dir_map_get_size_w8(void *proxy, double *out)
{
  uint8_t *map = *(uint8_t **)((uint8_t *)proxy + 0x08);
  uint8_t *grid = map ? *(uint8_t **)(map + 0x1a0) : NULL;
  if (!grid) return -1; /* Fallback to C++ warning log */
  sj_srv_map_size_pack(*(const int32_t *)(grid + 0x10),
                       *(const int32_t *)(grid + 0x14), out);
  return 0;
}
#endif

static int32_t sj_srv_dir_nv_ent_set_nil_r28(void *nv_ptr, const char *opt_str)
{
  uint8_t *nv = (uint8_t *)nv_ptr;
  if (opt_str != NULL || *(const uintptr_t *)nv != (g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_NV_ENTITY].vtbl_rva))
    return -1;
  if (*(const uint64_t *)(nv + 0x40) != UINT64_MAX) {
    *(uint64_t *)(nv + 0x40) = UINT64_MAX;
    sj_srv_nv_mark_dirty(nv);
  } else if (nv[0x08] & 0x04u) {
    sj_srv_nv_mark_dirty(nv);
  }
  return 0;
}

static int32_t sj_srv_dir_nv_ent_set_local_nil_r28(void *nv_ptr, const char *opt_str)
{
  uint8_t *nv = (uint8_t *)nv_ptr;
  if (opt_str != NULL || *(const uintptr_t *)nv != (g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_NV_ENTITY].vtbl_rva))
    return -1;
  *(uint64_t *)(nv + 0x40) = UINT64_MAX;
  if (nv[0x08] != 0x0bu)
    nv[0x08] |= 0x0cu;
  return 0;
}

/* See create.inc for the active, GC-rooted version. */
static int sj_srv_verify_direct_bridge(void)
{
  static const uint8_t sig_tr_upd[8]   = {0x4c, 0x8b, 0xdc, 0x49, 0x89, 0x5b, 0x08, 0x49};
#if FL_GAME_BUILD == 765779
  static const uint8_t sig_p_vel[8]    = {0x4c, 0x8b, 0x41, 0x78, 0x4d, 0x85, 0xc0, 0x75};
  static const uint8_t sig_p_mspd[8]   = {0xf3, 0x0f, 0x10, 0x49, 0x58, 0xf3, 0x0f, 0x10};
#else
  static const uint8_t sig_p_vel[8]    = {0x4c, 0x8b, 0x81, 0xb8, 0x00, 0x00, 0x00, 0x4d};
  static const uint8_t sig_p_mspd[8]   = {0xf3, 0x0f, 0x10, 0x89, 0x98, 0x00, 0x00, 0x00};
#endif
  static const uint8_t sig_a_done[8]   = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_a_len[8]    = {0x48, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0x48};
  static const uint8_t sig_a_time[8]   = {0x83, 0xb9, 0x90, 0x00, 0x00, 0x00, 0x01, 0x75};
  static const uint8_t sig_a_nfr[8]    = {0x48, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0x48};
  static const uint8_t sig_a_fr[8]     = {0x48, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0x4c};
  static const uint8_t sig_a_dt[8]     = {0xf3, 0x0f, 0x10, 0x41, 0x2c, 0x0f, 0x2e, 0xc1};
  static const uint8_t sig_a_rt[8]     = {0x38, 0x91, 0x98, 0x00, 0x00, 0x00, 0x74, 0x10};
  static const uint8_t sig_m_tile[8]   = {0x48, 0x8b, 0x81, 0xa0, 0x01, 0x00, 0x00, 0xf3};
  static const uint8_t sig_m_vg[8]     = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c};
  static const uint8_t sig_tr_sp[8]    = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_p_sp[8]     = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48};
#if FL_GAME_BUILD == 765779
  static const uint8_t sig_p_mv[8]     = {0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0x41, 0x28};
#else
  static const uint8_t sig_p_mv[8]     = {0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0x41, 0x68};
#endif
  static const uint8_t sig_a_pl[8]     = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8b};
  static const uint8_t sig_nv_md[7]    = {0xc6, 0x41, 0x08, 0x0b, 0x48, 0x8b, 0x15};
  static const uint8_t sig_m_txy[8]    = {0x85, 0xd2, 0x78, 0x2b, 0x4c, 0x8b, 0x89, 0xa0};
  static const uint8_t sig_tr_plat[8]  = {0x88, 0x91, 0x9c, 0x01, 0x00, 0x00, 0xc3, 0xcc};
  static const uint8_t sig_a_shd[16]   = {
    0xf3, 0x0f, 0x10, 0x05, 0x00, 0x00, 0x00, 0x00,
    0x0f, 0x57, 0xd2, 0x48, 0x8d, 0x44, 0x24, 0x10
  };
  static const uint8_t mask_a_shd[16]  = {
    0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
  };
  static const uint8_t sig_a_ero[8]    = {0x4c, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0xf3};
  static const uint8_t sig_a_hat[8]    = {0x48, 0x8b, 0x89, 0xf0, 0x00, 0x00, 0x00, 0xe9};
  static const uint8_t sig_s_pl1[8]    = {0x4c, 0x8b, 0xdc, 0x55, 0x41, 0x54, 0x41, 0x56};
  static const uint8_t sig_s_pl2[8]    = {0x4c, 0x8b, 0xdc, 0x55, 0x41, 0x54, 0x41, 0x55};
  static const uint8_t sig_hs_ct[8]    = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_s_prm[8]    = {0x40, 0x55, 0x41, 0x54, 0x41, 0x55, 0x48, 0x83};
  static const uint8_t sig_a_csb[8]    = {0x48, 0x83, 0xec, 0x48, 0x48, 0x83, 0xb9, 0x50};
#if FL_GAME_BUILD == 765779
  static const uint8_t sig_e_ret[8]    = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83};
#else
  static const uint8_t sig_e_ret[8]    = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57};
#endif
  static const uint8_t sig_nm_ge[8]    = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_em_ce[8]    = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74};
  static const uint8_t sig_k_alc[8]    = {0x48, 0x83, 0xec, 0x48, 0x33, 0xc0, 0x48, 0x8b};
  static const uint8_t sig_ep_ct[8]    = {0x48, 0x89, 0x11, 0x4c, 0x8b, 0x82, 0xf0, 0x00};
  static const uint8_t sig_m_tc3[8]    = {0x48, 0x83, 0xec, 0x18, 0x48, 0x8b, 0x81, 0xa0};
  static const uint8_t sig_m_tvis[8]   = {0x48, 0x83, 0xec, 0x48, 0x4c, 0x8b, 0x89, 0xa8};
  static const uint8_t sig_pf_p2c[8]   = {0x48, 0x8b, 0x41, 0x20, 0xf3, 0x0f, 0x10, 0x25};
  static const uint8_t sig_pf_hop[8]   = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x4c, 0x8b, 0x89};
  static const uint8_t sig_pf_addw_srv[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83};
  static const uint8_t sig_pf_addw_cli[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c};
  const uint8_t *sig_pf_addw = g_srv_rvas->is_client ? sig_pf_addw_cli : sig_pf_addw_srv;
  static const uint8_t sig_pf_remw[8]  = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c};
  static const uint8_t sig_e_cpred[8]  = {0x40, 0x53, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b};
  static const uint8_t sig_e_onsp[8]   = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x56, 0x48, 0x83};
  static const uint8_t sig_em_getg[8]  = {0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83};
  static const uint8_t sig_sim_lua[] = {0x40,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0x30,0x01,0x00,0x00};
  static const uint8_t sig_nm_ref[8]   = {0x48, 0x85, 0xd2, 0x74, 0x13, 0x48, 0x8b, 0x89};
  static const uint8_t sig_m_tco[8]    = {0x4c, 0x8b, 0x89, 0xa0, 0x01, 0x00, 0x00, 0xf3};
  static const uint8_t sig_m_txy7[8]   = {0x48, 0x8b, 0x81, 0xa0, 0x01, 0x00, 0x00, 0xf3};
  /* Exact 14B prologue of cFollowerComponent::SetOffset (srv 0x0aa180 / cli 0x0b57f0),
     including movss xmm1, [rdx] (f3 0f 10 0a) proving const float v[3] pointer ABI. */
  static const uint8_t sig_fol_off[14] = {
    0x83, 0x79, 0x4c, 0x00, 0x0f, 0x84, 0x88, 0x00,
    0x00, 0x00, 0xf3, 0x0f, 0x10, 0x0a
  };

  /* Exact 16B prologue of cFollowerComponent::FollowSymbol (srv 0x0aa4b0 / cli 0x0b5b20):
     mov [rsp+8],rbx; mov [rsp+0x10],rbp; mov [rsp+0x18],rsi; push rdi (7-arg ABI). */
  static const uint8_t sig_fol_stop[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
  };

  if (!sj_srv_verify_bytes(g_srv_rvas->direct.fn_tr_update, sig_tr_upd, 8, "DB::cTransform::Update") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_get_vel, sig_p_vel, 8, "DB::cPhys::GetVel") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_get_mspeed, sig_p_mspd, 8, "DB::cPhys::GetMSpeed") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_done, sig_a_done, 8, "DB::cAnim::Done") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_len, sig_a_len, 8, "DB::cAnim::GetLen") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_time, sig_a_time, 8, "DB::cAnim::GetTime") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_nframes, sig_a_nfr, 8, "DB::cAnim::GetNFrames") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_frame, sig_a_fr, 8, "DB::cAnim::GetFrame") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_dtmult, sig_a_dt, 8, "DB::cAnim::SetDTMult") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_raytest, sig_a_rt, 8, "DB::cAnim::SetRayTest") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tile, sig_m_tile, 8, "DB::cMap::GetTile") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_is_vground, sig_m_vg, 8, "DB::cMap::IsVGround") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_tr_set_pos, sig_tr_sp, 8, "DB::cTransform::SetPos") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_set_pos, sig_p_sp, 8, "DB::cPhys::SetPos") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_set_mvel, sig_p_mv, 8, "DB::cPhys::SetMVel") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_play, sig_a_pl, 8, "DB::cAnim::PlayAnim") ||
      !sj_srv_verify_bytes(g_srv_rvas->nv.mark_dirty, sig_nv_md, sizeof(sig_nv_md), "DB::cNetVar::MarkDirty") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tile_xy, sig_m_txy, 8, "DB::cMap::GetTileXY") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_tr_set_on_plat, sig_tr_plat, 8, "DB::cTr::SetOnPlat") ||
      !sj_srv_verify_bytes_masked(g_srv_rvas->direct.fn_anim_ovr_shade, sig_a_shd, mask_a_shd, sizeof(sig_a_shd), "DB::cAnim::OvrShade") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_erosion, sig_a_ero, 8, "DB::cAnim::SetErosion") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_hat_off, sig_a_hat, 8, "DB::cAnim::SetHatOff") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_snd_play1, sig_s_pl1, 8, "DB::cSnd::Play1") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_snd_play2, sig_s_pl2, 8, "DB::cSnd::Play2") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_hs_ctor, sig_hs_ct, 8, "DB::HashedStr::ctor") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_snd_setparam, sig_s_prm, 8, "DB::cSnd::SetParam") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_csbo, sig_a_csb, 8, "DB::cAnim::SetCSBO") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_retire, sig_e_ret, 8, "DB::cEnt::Retire") ||
      !sj_srv_verify_bytes(g_srv_rvas->nv.nm_get_ent_by_netid, sig_nm_ge, 8, "DB::NM::GetEntByNID") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_em_create_ent, sig_em_ce, 8, "DB::cEM::CreateEnt") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_klei_alloc, sig_k_alc, 8, "DB::KleiAlloc") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_proxy_ctor, sig_ep_ct, 8, "DB::EntProxy::ctor") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tcenter3, sig_m_tc3, 8, "DB::cMap::GetTCenter3") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_tile_visited, sig_m_tvis, 8, "DB::cMap::TileVisited") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_pos_to_cell, sig_pf_p2c, 8, "DB::cPF::PosToCell") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_has_hoppable, sig_pf_hop, 8, "DB::cPF::HasHoppable") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_add_wall, sig_pf_addw, 8, "DB::cPF::AddWall") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_rem_wall, sig_pf_remw, 8, "DB::cPF::RemWall") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_can_pred_mvmt, sig_e_cpred, 8, "DB::cEnt::CanPredMvmt") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tcoords, sig_m_tco, 8, "DB::cMap::GetTCoords") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_txy, sig_m_txy7, 8, "DB::cMap::GetTXY") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_fol_set_offset, sig_fol_off, sizeof(sig_fol_off), "DB::cFollower::SetOffset") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_fol_stop, sig_fol_stop, sizeof(sig_fol_stop), "DB::cFollower::FollowSymbol")) {
    return 0;
  }
  g_srv_spawn_prefab_ok = 0;
  if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_sim_call_lua, sig_sim_lua, sizeof(sig_sim_lua), "Spawn::Sim::CallLua") &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_on_spawned, sig_e_onsp, 8, "Spawn::cEnt::OnSpawned") &&
      (g_srv_opt6_getent_hooked ||
       sj_srv_verify_bytes(g_srv_rvas->core.entmgr_get_by_guid, sig_em_getg, 8, "Spawn::cEM::GetByGUID")) &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_nm_reference, sig_nm_ref, 8, "Spawn::cNM::Reference")) {
    g_srv_spawn_prefab_ok = 1;
  }
  g_srv_direct_verified = 1;
  return 1;
}

/* =========================================================================
** Opt 11: Win32 Mmap ZIP O(1) EOCD/CD Reader + Reusable LLP64 Zlib Engine
** ========================================================================= */

static inline uint16_t sj_rd16le(const uint8_t *p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t sj_rd32le(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static uint32_t sj_zip_path_hash(const char *s, size_t len)
{
  uint32_t h = 2166136261U;
  size_t i;
  for (i = 0; i < len; i++) {
    uint8_t c = (uint8_t)s[i];
    if (c == '\\') c = '/';
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + 32);
    h ^= c;
    h *= 16777619U;
  }
  return h ? h : 1U;
}

static int sj_zip_path_eq(const char *a, size_t alen, const char *b, size_t blen)
{
  size_t i;
  if (alen != blen)
    return 0;
  for (i = 0; i < alen; i++) {
    uint8_t ca = (uint8_t)a[i];
    uint8_t cb = (uint8_t)b[i];
    if (ca == '\\') ca = '/';
    if (cb == '\\') cb = '/';
    if (ca >= 'A' && ca <= 'Z') ca = (uint8_t)(ca + 32);
    if (cb >= 'A' && cb <= 'Z') cb = (uint8_t)(cb + 32);
    if (ca != cb)
      return 0;
  }
  return 1;
}

SJ_SRV_API void sj_srv_zip_free(SjWinZipIndex *idx)
{
  if (!idx) return;
  free(idx->slots);
  memset(idx, 0, sizeof(*idx));
}

SJ_SRV_API int sj_srv_zip_parse(SjWinZipIndex *idx, const uint8_t *buf, size_t sz)
{
  size_t min_pos, pos;
  int found = 0;
  uint16_t nentries;
  uint32_t cd_size, cd_off;
  uint32_t cap, mask, i;
  size_t cur;

  memset(idx, 0, sizeof(*idx));
  if (!buf || sz < 22)
    return 0;

  min_pos = (sz > 65557) ? (sz - 65557) : 0;
  pos = sz - 22;
  for (;;) {
    if (sj_rd32le(buf + pos) == 0x06054b50U) {
      uint16_t comment_len = sj_rd16le(buf + pos + 20);
      if (pos + 22 + comment_len == sz) {
        found = 1;
        break;
      }
    }
    if (pos == min_pos)
      break;
    pos--;
  }
  if (!found)
    return 0;

  /* Reject multi-disk / ZIP64 sentinels cleanly. */
  if (sj_rd16le(buf + pos + 4) != 0 || sj_rd16le(buf + pos + 6) != 0)
    return 0;
  nentries = sj_rd16le(buf + pos + 10);
  cd_size  = sj_rd32le(buf + pos + 12);
  cd_off   = sj_rd32le(buf + pos + 16);
  if (nentries == 0xffffU || cd_size == 0xffffffffU || cd_off == 0xffffffffU)
    return 0;
  if (sj_rd16le(buf + pos + 8) != nentries || (uint64_t)cd_off + cd_size > pos)
    return 0;

  cap = 64U;
  while (cap < (uint32_t)nentries * 2U) {
    if (cap > 0x1000000U)
      return 0;
    cap <<= 1;
  }
  idx->slots = (SjWinZipEntry *)calloc(cap, sizeof(SjWinZipEntry));
  if (!idx->slots)
    return 0;
  idx->base = buf;
  idx->size = sz;
  idx->data_end = cd_off;
  idx->cap  = cap;
  idx->mask = mask = cap - 1;

  cur = cd_off;
  for (i = 0; i < nentries; i++) {
    uint16_t method, nlen, elen, clen;
    uint32_t csz, usz, lhoff, h, slot;
    if (cur + 46 > (size_t)cd_off + cd_size) {
      sj_srv_zip_free(idx);
      return 0;
    }
    if (sj_rd32le(buf + cur) != 0x02014b50U) {
      sj_srv_zip_free(idx);
      return 0;
    }
    method = sj_rd16le(buf + cur + 10);
    csz    = sj_rd32le(buf + cur + 20);
    usz    = sj_rd32le(buf + cur + 24);
    nlen   = sj_rd16le(buf + cur + 28);
    elen   = sj_rd16le(buf + cur + 30);
    clen   = sj_rd16le(buf + cur + 32);
    lhoff  = sj_rd32le(buf + cur + 42);
    if (cur + 46 + nlen + elen + clen > (size_t)cd_off + cd_size) {
      sj_srv_zip_free(idx);
      return 0;
    }
    /* Do not cache ambiguous entries, encryption, other disks or ZIP64. */
    if (!nlen || csz == 0xffffffffU || usz == 0xffffffffU || lhoff >= cd_off ||
        (sj_rd16le(buf + cur + 8) & ~0x080eU) || sj_rd16le(buf + cur + 34) ||
        memchr(buf + cur + 46, 0, nlen)) {
      sj_srv_zip_free(idx);
      return 0;
    }
    {
      h = sj_zip_path_hash((const char *)(buf + cur + 46), nlen);
      slot = h & mask;
      while (idx->slots[slot].hash != 0) {
        const SjWinZipEntry *old = &idx->slots[slot];
        if (old->hash == h &&
            sj_zip_path_eq((const char *)(buf + old->name_off), old->name_len,
                           (const char *)(buf + cur + 46), nlen)) {
          sj_srv_zip_free(idx);
          return 0;
        }
        slot = (slot + 1) & mask;
      }
      idx->slots[slot].hash          = h;
      idx->slots[slot].local_hdr_off = lhoff;
      idx->slots[slot].comp_size     = csz;
      idx->slots[slot].uncomp_size   = usz;
      idx->slots[slot].method        = method;
      idx->slots[slot].flags         = sj_rd16le(buf + cur + 8);
      idx->slots[slot].name_len      = nlen;
      idx->slots[slot].name_off      = (uint32_t)(cur + 46);
      idx->count++;
    }
    cur += 46U + nlen + elen + clen;
  }
  return 1;
}

SJ_SRV_API const SjWinZipEntry *sj_srv_zip_find(const SjWinZipIndex *idx,
                                                const char *path)
{
  size_t len;
  uint32_t h, slot;

  if (!idx || !idx->slots || !path)
    return NULL;
  len = strlen(path);
  h = sj_zip_path_hash(path, len);
  slot = h & idx->mask;
  while (idx->slots[slot].hash != 0) {
    const SjWinZipEntry *e = &idx->slots[slot];
    if (e->hash == h &&
        sj_zip_path_eq((const char *)(idx->base + e->name_off), e->name_len, path, len)) {
      return e;
    }
    slot = (slot + 1) & idx->mask;
  }
  return NULL;
}

SJ_SRV_API int sj_srv_zip_get_data_slice(const SjWinZipIndex *idx,
                                         const SjWinZipEntry *ent,
                                         const uint8_t **out_ptr,
                                         uint32_t *out_comp_size)
{
  size_t lh, data_off;
  uint16_t nlen, elen;

  if (!idx || !idx->base || !ent || !out_ptr || !out_comp_size)
    return 0;
  lh = ent->local_hdr_off;
  if (lh + 30 > idx->size || sj_rd32le(idx->base + lh) != 0x04034b50U)
    return 0;
  nlen = sj_rd16le(idx->base + lh + 26);
  elen = sj_rd16le(idx->base + lh + 28);
  data_off = lh + 30 + nlen + elen;
  /* A central directory record alone cannot authorize a local read. */
  if (data_off + ent->comp_size > idx->data_end || nlen != ent->name_len ||
      (ent->method != 0 && ent->method != 8) ||
      (ent->method == 0 && ent->uncomp_size != ent->comp_size) ||
      sj_rd16le(idx->base + lh + 8) != ent->method ||
      sj_rd16le(idx->base + lh + 6) != ent->flags ||
      memcmp(idx->base + lh + 30, idx->base + ent->name_off, nlen))
    return 0;
  if (!(sj_rd16le(idx->base + lh + 6) & 8u) &&
      (sj_rd32le(idx->base + lh + 18) != ent->comp_size ||
       sj_rd32le(idx->base + lh + 22) != ent->uncomp_size))
    return 0;
  *out_ptr = idx->base + data_off;
  *out_comp_size = ent->comp_size;
  return 1;
}

/* Built-in DST zlib 1.2.3 function pointers (verified in Opt 11 init). */
typedef int (*srv_z_inflate_init2_fn)(SjZStreamWin64 *strm, int wbits,
                                      const char *version, int stream_size);
typedef int (*srv_z_inflate_reset_fn)(SjZStreamWin64 *strm);
typedef int (*srv_z_inflate_fn)(SjZStreamWin64 *strm, int flush);
typedef int (*srv_z_inflate_end_fn)(SjZStreamWin64 *strm);

FL_GLOBAL srv_z_inflate_init2_fn g_srv_z_init2 FL_INIT(NULL);
FL_GLOBAL srv_z_inflate_reset_fn g_srv_z_reset FL_INIT(NULL);
FL_GLOBAL srv_z_inflate_fn       g_srv_z_inflate FL_INIT(NULL);
FL_GLOBAL srv_z_inflate_end_fn   g_srv_z_end FL_INIT(NULL);
FL_GLOBAL int                    g_srv_zlib_verified FL_INIT(0);

FL_GLOBAL lua_CFunction          g_srv_orig_kleiloadlua FL_INIT(NULL);
FL_GLOBAL SRWLOCK                g_srv_zip_lock FL_INIT(SRWLOCK_INIT);
FL_GLOBAL int                    g_srv_zip_init_done FL_INIT(0);
FL_GLOBAL HANDLE                 g_srv_zip_hfile FL_INIT(INVALID_HANDLE_VALUE);
FL_GLOBAL HANDLE                 g_srv_zip_hmap FL_INIT(NULL);
FL_GLOBAL const uint8_t         *g_srv_zip_view FL_INIT(NULL);
FL_GLOBAL SjWinZipIndex          g_srv_scripts_zip;
FL_GLOBAL SjZStreamWin64         g_srv_zstrm;
FL_GLOBAL int                    g_srv_zstrm_ready FL_INIT(0);
FL_GLOBAL uint8_t               *g_srv_inflate_buf FL_INIT(NULL);
FL_GLOBAL size_t                 g_srv_inflate_cap FL_INIT(0);

static int sj_srv_zip_try_open_scripts(void)
{
  static const char *const candidates[] = {
    "../data/databundles/scripts.zip",
    "data/databundles/scripts.zip"
  };
  size_t i;

  if (g_srv_zip_init_done)
    return (g_srv_scripts_zip.slots != NULL);
  g_srv_zip_init_done = 1;

  for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
    LARGE_INTEGER fsz;
    HANDLE hf = CreateFileA(candidates[i], GENERIC_READ, FILE_SHARE_READ,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
      continue;
    if (!GetFileSizeEx(hf, &fsz) || fsz.QuadPart < 22 || fsz.QuadPart > (256LL << 20)) {
      CloseHandle(hf);
      continue;
    }
    HANDLE hm = CreateFileMappingA(hf, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hm) {
      CloseHandle(hf);
      continue;
    }
    const uint8_t *view = (const uint8_t *)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 0);
    if (!view) {
      CloseHandle(hm);
      CloseHandle(hf);
      continue;
    }
    if (!sj_srv_zip_parse(&g_srv_scripts_zip, view, (size_t)fsz.QuadPart)) {
      UnmapViewOfFile(view);
      CloseHandle(hm);
      CloseHandle(hf);
      continue;
    }
    g_srv_zip_hfile = hf;
    g_srv_zip_hmap  = hm;
    g_srv_zip_view  = view;
    return 1;
  }
  return 0;
}

static int sj_srv_loose_file_exists(const char *rel_path)
{
  char buf[512];
  if (GetFileAttributesA(rel_path) != INVALID_FILE_ATTRIBUTES)
    return 1;
  if (snprintf(buf, sizeof(buf), "../data/%s", rel_path) < (int)sizeof(buf) &&
      GetFileAttributesA(buf) != INVALID_FILE_ATTRIBUTES)
    return 1;
  if (snprintf(buf, sizeof(buf), "data/%s", rel_path) < (int)sizeof(buf) &&
      GetFileAttributesA(buf) != INVALID_FILE_ATTRIBUTES)
    return 1;
  return 0;
}

static int sj_srv_kleiloadlua_hook(lua_State *L)
{
  FL_ROUTE(3,NULL,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_kleiloadlua(L);
  size_t len=0;
  const char *fname = luaL_checklstring(L, 1, &len);
  const char *modname = luaL_optlstring(L, 2, NULL, NULL);
  const char *assetname = luaL_optlstring(L, 3, NULL, NULL);

  /* Fall back to stock for mod-manifest loads or non-scripts/ paths. */
  if (!fname || modname || len<9 || len>440 || len!=strlen(fname) ||
      (assetname && strcmp(assetname,fname)!=0) ||
      strstr(fname, "..") || strchr(fname, ':') || strchr(fname, '\\') ||
      strncmp(fname, "scripts/", 8) != 0)
    return g_srv_orig_kleiloadlua(L);

  if (sj_srv_loose_file_exists(fname))
    return g_srv_orig_kleiloadlua(L);

  AcquireSRWLockExclusive(&g_srv_zip_lock);
  if (!sj_srv_zip_try_open_scripts()) {
    ReleaseSRWLockExclusive(&g_srv_zip_lock);
    return g_srv_orig_kleiloadlua(L);
  }

  {
    const SjWinZipEntry *ent = sj_srv_zip_find(&g_srv_scripts_zip, fname);
    const uint8_t *comp_ptr = NULL;
    uint32_t comp_sz = 0;
    const char *lua_buf = NULL;
    size_t lua_len = 0;
    int ok = 0;

    if (ent && ent->uncomp_size <= (32U << 20) &&
        sj_srv_zip_get_data_slice(&g_srv_scripts_zip, ent, &comp_ptr, &comp_sz)) {
      if (ent->method == 0 && comp_sz == ent->uncomp_size) {
        lua_buf = (const char *)comp_ptr;
        lua_len = ent->uncomp_size;
        ok = 1;
      } else if (ent->method == 8 && g_srv_zlib_verified) {
        size_t need = (size_t)ent->uncomp_size + 1U;
        if (need > g_srv_inflate_cap) {
          size_t new_cap = g_srv_inflate_cap ? g_srv_inflate_cap : 65536U;
          while (new_cap < need)
            new_cap *= 2U;
          uint8_t *nb = (uint8_t *)realloc(g_srv_inflate_buf, new_cap);
          if (nb) {
            g_srv_inflate_buf = nb;
            g_srv_inflate_cap = new_cap;
          }
        }
        if (g_srv_inflate_buf && g_srv_inflate_cap >= need) {
          int zrc;
          if (!g_srv_zstrm_ready) {
            memset(&g_srv_zstrm, 0, sizeof(g_srv_zstrm));
            zrc = g_srv_z_init2(&g_srv_zstrm, -15, "1.2.3", (int)sizeof(SjZStreamWin64));
            if (zrc == 0)
              g_srv_zstrm_ready = 1;
          } else {
            zrc = g_srv_z_reset(&g_srv_zstrm);
          }
          if (g_srv_zstrm_ready && zrc == 0) {
            g_srv_zstrm.next_in   = comp_ptr;
            g_srv_zstrm.avail_in  = comp_sz;
            g_srv_zstrm.next_out  = g_srv_inflate_buf;
            g_srv_zstrm.avail_out = ent->uncomp_size;
            zrc = g_srv_z_inflate(&g_srv_zstrm, 4 /* Z_FINISH */);
            if (zrc == 1 /* Z_STREAM_END */ && g_srv_zstrm.total_out == ent->uncomp_size) {
              g_srv_inflate_buf[ent->uncomp_size] = 0;
              lua_buf = (const char *)g_srv_inflate_buf;
              lua_len = ent->uncomp_size;
              ok = 1;
            } else {
              g_srv_z_end(&g_srv_zstrm);
              g_srv_zstrm_ready = 0;
            }
          }
        }
      }
    }

    if (ok) {
      char stack_copy[16384];
      char *heap_copy = NULL;
      const char *load_src = lua_buf;
      int lrc;

      /* Release SRWLOCK BEFORE calling any Lua API (luaL_loadbuffer can
         longjmp on OOM; STORED view is immutable, DEFLATE buffer is shared). */
      if (ent->method == 8) {
        if (lua_len <= sizeof(stack_copy)) {
          memcpy(stack_copy, lua_buf, lua_len);
          load_src = stack_copy;
        } else {
          heap_copy = (char *)malloc(lua_len);
          if (heap_copy) {
            memcpy(heap_copy, lua_buf, lua_len);
            load_src = heap_copy;
          } else {
            ReleaseSRWLockExclusive(&g_srv_zip_lock);
            return g_srv_orig_kleiloadlua(L);
          }
        }
      }
      ReleaseSRWLockExclusive(&g_srv_zip_lock);

      lrc = luaL_loadbuffer(L, load_src, lua_len, fname);
      free(heap_copy);
      if (lrc != 0) {
        lua_pop(L,1);
        return g_srv_orig_kleiloadlua(L);
      }
      lua_setfuncchunkname(L, -1, fname);
      ++fl_zip_hits;
      return 1;
    }
  }

  ReleaseSRWLockExclusive(&g_srv_zip_lock);
  return g_srv_orig_kleiloadlua(L);
}

static int sj_srv_install_opt11_loadlua(void)
{
  static const uint8_t sig_reset[8]   = {0x48, 0x85, 0xc9, 0x74, 0x5a, 0x48, 0x8b, 0x51};
  static const uint8_t sig_init2[8]   = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83};
  static const uint8_t sig_inflate[8] = {0x89, 0x54, 0x24, 0x10, 0x53, 0x41, 0x55, 0x41};
  static const uint8_t sig_end[8]     = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_kll[16]    = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
  };
  uintptr_t orig = 0;

  if (!sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate_reset, sig_reset, 8, "zlib::inflateReset") ||
      !sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate_init2, sig_init2, 8, "zlib::inflateInit2_") ||
      !sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate, sig_inflate, 8, "zlib::inflate") ||
      !sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate_end, sig_end, 8, "zlib::inflateEnd")) {
    return 0;
  }
  g_srv_z_reset   = (srv_z_inflate_reset_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate_reset);
  g_srv_z_init2   = (srv_z_inflate_init2_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate_init2);
  g_srv_z_inflate = (srv_z_inflate_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate);
  g_srv_z_end     = (srv_z_inflate_end_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate_end);
  g_srv_zlib_verified = 1;

  if (!sj_srv_install_detour(g_srv_rvas->zip.kleiloadlua, sig_kll, sizeof(sig_kll), 10,
                             (uintptr_t)sj_srv_kleiloadlua_hook, &orig,
                             "kleiloadlua")) {
    return 0;
  }
  g_srv_orig_kleiloadlua = (lua_CFunction)orig;
  return 1;
}

/* =========================================================================
** Opt 12: cAnimManager::FindBuild & FindAnim Self-Verifying O(1) Caches
** ========================================================================= */

#define SJ_SRV_ANIM_BUILD_CACHE_SZ 64U
#define SJ_SRV_ANIM_ANIM_CACHE_SZ  128U

typedef struct SjSrvBuildCacheSlot {
  const void             *mgr;
  const SjMsvcBuildEntry *beg;
  const SjMsvcBuildEntry *end;
  uint32_t                hash;
  uint32_t                idx;
} SjSrvBuildCacheSlot;

typedef struct SjSrvAnimCacheSlot {
  const void            *mgr;
  const SjMsvcBankEntry *beg;
  const SjMsvcBankEntry *end;
  uint32_t               bank_hash;
  uint32_t               anim_hash;
  uint32_t               bank_idx;
  uint32_t               anim_idx;
} SjSrvAnimCacheSlot;

static SjSrvBuildCacheSlot g_srv_build_cache[SJ_SRV_ANIM_BUILD_CACHE_SZ];
static SjSrvAnimCacheSlot  g_srv_anim_cache[SJ_SRV_ANIM_ANIM_CACHE_SZ];

SJ_SRV_API void sj_srv_anim_cache_reset(void)
{
  memset(g_srv_build_cache, 0, sizeof(g_srv_build_cache));
  memset(g_srv_anim_cache, 0, sizeof(g_srv_anim_cache));
}

SJ_SRV_API void *sj_srv_anim_cache_lookup_build(const void *mgr,
                                                const SjMsvcBuildEntry *beg,
                                                const SjMsvcBuildEntry *end,
                                                uint32_t hash, int *out_hit)
{
  uint32_t slot = (hash * 2654435761u) & (SJ_SRV_ANIM_BUILD_CACHE_SZ - 1u);
  const SjSrvBuildCacheSlot *s = &g_srv_build_cache[slot];
  if (s->mgr == mgr && s->beg == beg && s->end == end && s->hash == hash) {
    size_t n = (end > beg) ? (size_t)(end - beg) : 0;
    if (s->idx < n && beg[s->idx].hash == hash) {
      if (out_hit) *out_hit = 1;
      return beg[s->idx].build_ptr;
    }
  }
  if (out_hit) *out_hit = 0;
  return NULL;
}

SJ_SRV_API void sj_srv_anim_cache_store_build(const void *mgr,
                                              const SjMsvcBuildEntry *beg,
                                              const SjMsvcBuildEntry *end,
                                              uint32_t hash, uint32_t idx)
{
  uint32_t slot = (hash * 2654435761u) & (SJ_SRV_ANIM_BUILD_CACHE_SZ - 1u);
  SjSrvBuildCacheSlot *s = &g_srv_build_cache[slot];
  s->mgr = mgr; s->beg = beg; s->end = end; s->hash = hash; s->idx = idx;
}

SJ_SRV_API const SjMsvcAnimEntry *sj_srv_anim_cache_lookup_anim(
    const void *mgr, const SjMsvcBankEntry *beg, const SjMsvcBankEntry *end,
    uint32_t bank_hash, uint32_t anim_hash, int *out_hit)
{
  uint32_t key = bank_hash ^ (anim_hash * 2654435761u);
  uint32_t slot = (key ^ (key >> 16)) & (SJ_SRV_ANIM_ANIM_CACHE_SZ - 1u);
  const SjSrvAnimCacheSlot *s = &g_srv_anim_cache[slot];
  if (s->mgr == mgr && s->beg == beg && s->end == end &&
      s->bank_hash == bank_hash && s->anim_hash == anim_hash) {
    size_t nb = (end > beg) ? (size_t)(end - beg) : 0;
    if (s->bank_idx < nb && beg[s->bank_idx].hash == bank_hash) {
      const SjMsvcBankEntry *b = &beg[s->bank_idx];
      size_t na = (b->anim_end > b->anim_beg) ? (size_t)(b->anim_end - b->anim_beg) : 0;
      if (s->anim_idx < na && b->anim_beg[s->anim_idx].hash == anim_hash) {
        if (out_hit) *out_hit = 1;
        return &b->anim_beg[s->anim_idx];
      }
    }
  }
  if (out_hit) *out_hit = 0;
  return NULL;
}

SJ_SRV_API void sj_srv_anim_cache_store_anim(
    const void *mgr, const SjMsvcBankEntry *beg, const SjMsvcBankEntry *end,
    uint32_t bank_hash, uint32_t anim_hash, uint32_t bank_idx, uint32_t anim_idx)
{
  uint32_t key = bank_hash ^ (anim_hash * 2654435761u);
  uint32_t slot = (key ^ (key >> 16)) & (SJ_SRV_ANIM_ANIM_CACHE_SZ - 1u);
  SjSrvAnimCacheSlot *s = &g_srv_anim_cache[slot];
  s->mgr = mgr; s->beg = beg; s->end = end;
  s->bank_hash = bank_hash; s->anim_hash = anim_hash;
  s->bank_idx = bank_idx; s->anim_idx = anim_idx;
}

#if FL_GAME_BUILD == 765779
typedef void *(*srv_find_build_fn)(void *mgr, const SjMsvcHashedString *hs);
#else
/* 768513 adds a missing-resource diagnostic flag to both entry points.
 * It has no effect on a verified hit. Forward it unchanged on every miss. */
typedef void *(*srv_find_build_fn)(void *mgr, const SjMsvcHashedString *hs, uint8_t report_missing);
#endif
typedef void *(*srv_find_anim_fn)(void *mgr, const SjMsvcHashedString *bank,
#if FL_GAME_BUILD == 765779
                                  const SjMsvcHashedString *anim, int32_t facing);
#else
                                  const SjMsvcHashedString *anim, int32_t facing, uint8_t report_missing);
#endif
typedef void *(*srv_get_facing_fn)(const void *bank_anim, int32_t facing);

static srv_find_build_fn g_srv_orig_find_build = NULL;
static srv_find_anim_fn  g_srv_orig_find_anim  = NULL;

#if FL_GAME_BUILD == 765779
static void *sj_srv_find_build_fast(void *mgr, const SjMsvcHashedString *hs)
#else
static void *sj_srv_find_build_fast(void *mgr, const SjMsvcHashedString *hs, uint8_t report_missing)
#endif
{
  const uint8_t *m = (const uint8_t *)mgr;
  const SjMsvcBuildEntry *beg = *(const SjMsvcBuildEntry *const *)(m + 0xe0);
  const SjMsvcBuildEntry *end = *(const SjMsvcBuildEntry *const *)(m + 0xe8);
  uint32_t hash = hs->hash;
  int hit = 0;
  void *res = sj_srv_anim_cache_lookup_build(mgr, beg, end, hash, &hit);
  if (hit)
    return res;

  if (beg && end > beg) {
    size_t lo = 0, hi = (size_t)(end - beg);
    while (lo < hi) {
      size_t mid = lo + ((hi - lo) >> 1);
      if (beg[mid].hash < hash) lo = mid + 1;
      else hi = mid;
    }
    if (lo < (size_t)(end - beg) && beg[lo].hash == hash) {
      sj_srv_anim_cache_store_build(mgr, beg, end, hash, (uint32_t)lo);
      return beg[lo].build_ptr;
    }
  }
#if FL_GAME_BUILD == 765779
  return g_srv_orig_find_build(mgr, hs);
#else
  return g_srv_orig_find_build(mgr, hs, report_missing);
#endif
}

static void *sj_srv_find_anim_fast(void *mgr, const SjMsvcHashedString *bank,
#if FL_GAME_BUILD == 765779
                                   const SjMsvcHashedString *anim, int32_t facing)
#else
                                   const SjMsvcHashedString *anim, int32_t facing, uint8_t report_missing)
#endif
{
  const uint8_t *m = (const uint8_t *)mgr;
  const SjMsvcBankEntry *beg = *(const SjMsvcBankEntry *const *)(m + 0xc0);
  const SjMsvcBankEntry *end = *(const SjMsvcBankEntry *const *)(m + 0xc8);
  uint32_t bh = bank->hash, ah = anim->hash;
  int hit = 0;
  const SjMsvcAnimEntry *ae = sj_srv_anim_cache_lookup_anim(mgr, beg, end, bh, ah, &hit);
  if (hit) {
    return ((srv_get_facing_fn)(g_srv_base + g_srv_rvas->anim.get_facing))(
        &ae->bank_anim_data[0], facing);
  }

  if (beg && end > beg) {
    size_t blo = 0, bhi = (size_t)(end - beg);
    while (blo < bhi) {
      size_t mid = blo + ((bhi - blo) >> 1);
      if (beg[mid].hash < bh) blo = mid + 1;
      else bhi = mid;
    }
    if (blo < (size_t)(end - beg) && beg[blo].hash == bh) {
      const SjMsvcAnimEntry *ab = beg[blo].anim_beg;
      const SjMsvcAnimEntry *ae_end = beg[blo].anim_end;
      if (ab && ae_end > ab) {
        size_t alo = 0, ahi = (size_t)(ae_end - ab);
        while (alo < ahi) {
          size_t mid = alo + ((ahi - alo) >> 1);
          if (ab[mid].hash < ah) alo = mid + 1;
          else ahi = mid;
        }
        if (alo < (size_t)(ae_end - ab) && ab[alo].hash == ah) {
          sj_srv_anim_cache_store_anim(mgr, beg, end, bh, ah,
                                       (uint32_t)blo, (uint32_t)alo);
          return ((srv_get_facing_fn)(g_srv_base + g_srv_rvas->anim.get_facing))(
              &ab[alo].bank_anim_data[0], facing);
        }
      }
    }
  }
#if FL_GAME_BUILD == 765779
  return g_srv_orig_find_anim(mgr, bank, anim, facing);
#else
  return g_srv_orig_find_anim(mgr, bank, anim, facing, report_missing);
#endif
}

static int sj_srv_install_opt12_anim_cache(int *out_build, int *out_anim)
{
  static const uint8_t sig_fb[16] = {
#if FL_GAME_BUILD == 765779
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xec, 0x30, 0x4c, 0x8b, 0x89, 0xe8, 0x00, 0x00
#else
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x30, 0x4c
#endif
  };
  static const uint8_t sig_fa[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
  };
  static const uint8_t sig_gf[8] = {
    0x83, 0xfa, 0x08, 0x77, 0x3e, 0x4c, 0x8d, 0x05
  };
  uintptr_t o_fb = 0, o_fa = 0;
  int ok_b = 0, ok_a = 0;

  sj_srv_anim_cache_reset();
  if (sj_srv_install_detour(g_srv_rvas->anim.find_build, sig_fb, sizeof(sig_fb), 10,
                            (uintptr_t)sj_srv_find_build_fast, &o_fb,
                            "cAnimManager::FindBuild")) {
    g_srv_orig_find_build = (srv_find_build_fn)o_fb;
    ok_b = 1;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->anim.get_facing, sig_gf, 8, "cAnimBank::GetFacing") &&
      sj_srv_install_detour(g_srv_rvas->anim.find_anim, sig_fa, sizeof(sig_fa), 10,
                            (uintptr_t)sj_srv_find_anim_fast, &o_fa,
                            "cAnimManager::FindAnim")) {
    g_srv_orig_find_anim = (srv_find_anim_fn)o_fa;
    ok_a = 1;
  }
  *out_build = ok_b;
  *out_anim = ok_a;
  return (ok_b || ok_a);
}

/* =========================================================================
** Opt 13: Fast C++ Proxy Hot Paths
**   - EntityProxy::HasAnyTag & HasAllTags (zero-Lua-API TValue loop)
**   - PhysicsProxy::SetCollisionMask (zero-Lua-API TValue OR loop)
**   - EntityProxy::SetParent (zero-Lua-API TValue fast path)
**   - PathfinderProxy::IsClear (zero-Lua-API TValue + direct GCtab scan)
**   - SimProxy::FindEntities_Registered (reusable vector + gather_ints)
** ========================================================================= */

SJ_SRV_API int sj_srv_tagset_match_multi(const uint32_t *tags, uint32_t count,
                                         const uint32_t *query, size_t nq,
                                         int require_all)
{
  size_t i;
  if (!query || nq == 0 || !tags || count == 0)
    return 0;
  if (require_all) {
    for (i = 0; i < nq; i++) {
      if (!sj_srv_tagset_has_tag(tags, count, query[i]))
        return 0;
    }
    return 1;
  }
  for (i = 0; i < nq; i++) {
    if (sj_srv_tagset_has_tag(tags, count, query[i]))
      return 1;
  }
  return 0;
}

/* Pathfinder::IsClear flag hash table (verified @ 0x06c271..0x06c325) */
SJ_SRV_API int sj_srv_pf_apply_flag_hash(uint8_t flags[6], uint32_t hash, uint8_t val)
{
  switch (hash) {
    case 0x2583a46fu: flags[0] = val; return 1; /* ignorecreep  -> [rdi+0] */
    case 0x6080a217u: flags[1] = val; return 1; /* ignorewalls  -> [rdi+1] */
    case 0xdb2e7e95u: flags[2] = val; return 1; /* allowocean   -> [rdi+2] */
    case 0x9390a778u: flags[3] = val; return 1; /* flags[3]     -> [rdi+3] */
    case 0x173fbd9du: flags[4] = val; return 1; /* ignoreland   -> [rdi+4] */
    case 0x5784f61fu: flags[5] = val; return 1; /* flags[5]     -> [rdi+5] */
    default: return 0;
  }
}

typedef int (*srv_proxy_mfn_t)(void *proxy, lua_State *L);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_has_any_tag FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_has_all_tags FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_set_cmask FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_set_parent FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_pf_isclear FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_find_ents_reg FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_map_tcoords FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_map_txy FL_INIT(NULL);

/* Opt 13 v2 (R30B Opt 73E): Trailing-nil trim length kernel for toarrayornil (0x11cda0). */
SJ_SRV_API int sj_srv_toarrayornil_trim_len(const uint8_t *is_nil_flags, int top)
{
  int n = top;
  if (!is_nil_flags || n <= 0)
    return 0;
  while (n > 0 && is_nil_flags[n - 1] != 0u)
    n--;
  return n;
}

static int sj_srv_map_get_tcoords_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(6,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_map_tcoords(proxy,L);
  /* Win64 MSVC sret ABI: (rcx=map, rdx=out_f2, r8=in_pos3) verified @ 0x06deb8! */
  typedef float *(*map_tcoords_fn)(void *map, float out2[2], const float pos[3]);
  TValue *base = L->base;
  TValue *top  = L->top;
  if ((top - base) >= 3 &&
      tvisnumber(&base[0]) && tvisnumber(&base[1]) && tvisnumber(&base[2])) {
    void *map = *(void **)((uint8_t *)proxy + 0x08);
    if (map) {
      float pos[3], out[2];
      pos[0] = (float)numberVnum(&base[0]);
      pos[1] = (float)numberVnum(&base[1]);
      pos[2] = (float)numberVnum(&base[2]);
      out[0] = 0.0f; out[1] = 0.0f;
      ((map_tcoords_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_tcoords))(map, out, pos);
      setnumV(&base[0], (double)out[0]);
      setnumV(&base[1], (double)out[1]);
      L->top = base + 2;
      return 2;
    }
  }
  return g_srv_orig_map_tcoords(proxy, L);
}

static int sj_srv_map_get_txy_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(7,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_map_txy(proxy,L);
  typedef void (*map_txy_fn)(void *map, const float pos[3], int32_t *out_x, int32_t *out_y);
  TValue *base = L->base;
  TValue *top  = L->top;
  if ((top - base) >= 3 &&
      tvisnumber(&base[0]) && tvisnumber(&base[1]) && tvisnumber(&base[2])) {
    void *map = *(void **)((uint8_t *)proxy + 0x08);
    if (map) {
      float pos[3];
      int32_t tx = 0, ty = 0;
      pos[0] = (float)numberVnum(&base[0]);
      pos[1] = (float)numberVnum(&base[1]);
      pos[2] = (float)numberVnum(&base[2]);
      ((map_txy_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_txy))(map, pos, &tx, &ty);
      setnumV(&base[0], (double)tx);
      setnumV(&base[1], (double)ty);
      L->top = base + 2;
      return 2;
    }
  }
  return g_srv_orig_map_txy(proxy, L);
}

FL_GLOBAL lua_CFunction fl_stock_array;
static int sj_srv_toarrayornil_hook(lua_State *L)
{
  FL_ROUTE(4,NULL,L,0);
  if (!fl_vm_ok(L)) return fl_stock_array(L);
  TValue *base = L->base;
  int n = (int)(L->top - base);
  while (n > 0 && tvisnil(&base[n - 1]))
    n--;
  if (n <= 0)
    return 0;
  lua_createtable(L, n, 0);
  {
    GCtab *res = tabV(L->top - 1);
    base = L->base; /* reload after potential stack grow / GC */
    if (res && res->asize > (uint32_t)n && !fl_requires_barrier(G(L), obj2gco(res))) {
      TValue *arr = tvref(res->array);
      int i;
      for (i = 0; i < n; i++)
        arr[i + 1].u64 = base[i].u64;
      return 1;
    }
  }
  {
    int i;
    for (i = 1; i <= n; i++) {
      lua_pushvalue(L, i);
      lua_rawseti(L, -2, i);
    }
    return 1;
  }
}

static int sj_srv_ent_has_multitag_fast(void *proxy, lua_State *L,
                                        int require_all, srv_proxy_mfn_t orig)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  ptrdiff_t nargs;
  uint32_t q[16];
  ptrdiff_t i;
  const SjMsvcTagSet *ts;

  if (!ent) {
    lua_pushboolean(L, 0);
    return 1;
  }
  nargs = L->top - L->base;
  if (nargs <= 0) {
    lua_pushboolean(L, 0);
    return 1;
  }
  if (nargs > 16)
    return orig(proxy, L);

  for (i = 0; i < nargs; i++) {
    const TValue *tv = L->base + i;
    if (tvisstr(tv)) {
      const GCstr *s = strV(tv);
      q[i] = sj_srv_string_hash_len(strdata(s), s->len);
    } else if (tvisnum(tv)) {
      q[i] = (uint32_t)(int64_t)numV(tv);
    } else {
      return orig(proxy, L);
    }
  }
  ts = (const SjMsvcTagSet *)(ent + 0x150);
  lua_pushboolean(L, sj_srv_tagset_match_multi(ts->data, ts->count, q,
                                               (size_t)nargs, require_all));
  return 1;
}

static int sj_srv_ent_has_any_tag_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(8,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_has_any_tag(proxy,L);
  return sj_srv_ent_has_multitag_fast(proxy, L, 0, g_srv_orig_has_any_tag);
}

static int sj_srv_ent_has_all_tags_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(9,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_has_all_tags(proxy,L);
  return sj_srv_ent_has_multitag_fast(proxy, L, 1, g_srv_orig_has_all_tags);
}

static int sj_srv_phys_set_cmask_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(10,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_set_cmask(proxy,L);
  typedef void (*set_cmask_fn)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const TValue *tv;
  uint16_t mask = 0;

  if (!comp)
    return g_srv_orig_set_cmask(proxy, L);
  for (tv = L->base; tv < L->top; tv++) {
    if (!tvisnum(tv))
      return g_srv_orig_set_cmask(proxy, L);
    mask |= (uint16_t)(int64_t)numV(tv);
  }
  ((set_cmask_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(comp, mask);
  return 0;
}

static int sj_srv_ent_set_parent_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(11,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_set_parent(proxy,L);
  const ptrdiff_t nargs = L->top - L->base;
  void *parent_proxy = NULL;
  if (nargs > 1 || nargs < 0) return g_srv_orig_set_parent(proxy,L);
  if (nargs == 1 && !tvisnil(L->base)) {
    if (!tvisudata(L->base)) return g_srv_orig_set_parent(proxy,L);
    GCudata *ud = udataV(L->base);
    if (ud->len < 0x18u) return g_srv_orig_set_parent(proxy,L);
    const uint8_t *payload = (const uint8_t *)uddata(ud);
    if (*(void *const *)(payload + 0x08) !=
          (const void *)(g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_ENTITY].tag_rva))
      return g_srv_orig_set_parent(proxy,L);
    parent_proxy = *(void *const *)payload;
    if (!parent_proxy) return g_srv_orig_set_parent(proxy,L);
  }
  /* Match the original argument list exactly when a platform, pending sleep
     callback, retired object or same-tick spawn rules out the leaf call. */
  int result = sj_srv_dir_ent_set_parent_r28(proxy, parent_proxy);
  return result < 0 ? g_srv_orig_set_parent(proxy,L) : result;
}

static int sj_srv_pf_isclear_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(12,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_pf_isclear(proxy,L);
  typedef void (*w2t_fn)(void *pf, const float pos[3], int32_t out_xy[2]);
  typedef uint8_t (*isclear_fn)(void *pf, const int32_t p1[3],
                                const int32_t p2[3], const uint8_t flags[6]);
  ptrdiff_t nargs = L->top - L->base;
  uint8_t flags[6] = {0, 0, 0, 0, 0, 0};
  float p1[3], p2[3];
  int32_t t1[3] = {2, 0, 0}, t2[3] = {2, 0, 0};
  void *pf;
  int i;

  if (nargs < 6)
    return g_srv_orig_pf_isclear(proxy, L);
  for (i = 0; i < 6; i++) {
    if (!tvisnum(L->base + i))
      return g_srv_orig_pf_isclear(proxy, L);
  }
  if (nargs >= 7 && !tvisnil(L->base + 6)) {
    const TValue *ftv = L->base + 6;
    const GCtab *t;
    uint32_t hmask, hi;
    const Node *nodes;
    if (!tvistab(ftv))
      return g_srv_orig_pf_isclear(proxy, L);
    t = tabV(ftv);
    if (t->asize > 0) {
      /* If array part has non-nil entries, fall back to stock lua_next */
      uint32_t ai;
      const TValue *arr = tvref(t->array);
      for (ai = 0; ai < t->asize; ai++) {
        if (!tvisnil(&arr[ai]))
          return g_srv_orig_pf_isclear(proxy, L);
      }
    }
    hmask = t->hmask;
    nodes = noderef(t->node);
    if (hmask > 0) {
      for (hi = 0; hi <= hmask; hi++) {
        const Node *nd = &nodes[hi];
        if (tvisnil(&nd->val))
          continue;
        if (!tvisstr(&nd->key))
          return g_srv_orig_pf_isclear(proxy, L);
        if (!tvisbool(&nd->val))
          return g_srv_orig_pf_isclear(proxy, L);
        {
          const GCstr *ks = strV(&nd->key);
          uint32_t h = sj_srv_string_hash_len(strdata(ks), ks->len);
          sj_srv_pf_apply_flag_hash(flags, h, tvistrue(&nd->val) ? 1 : 0);
        }
      }
    }
  }

  p1[0] = (float)numV(L->base + 0);
  p1[1] = (float)numV(L->base + 1);
  p1[2] = (float)numV(L->base + 2);
  p2[0] = (float)numV(L->base + 3);
  p2[1] = (float)numV(L->base + 4);
  p2[2] = (float)numV(L->base + 5);

  pf = *(void **)((uint8_t *)proxy + 0x08);
  if (!pf)
    return g_srv_orig_pf_isclear(proxy, L);
  ((w2t_fn)(g_srv_base + g_srv_rvas->proxies.pf_world_to_tile))(pf, p1, &t1[1]);
  ((w2t_fn)(g_srv_base + g_srv_rvas->proxies.pf_world_to_tile))(pf, p2, &t2[1]);
  lua_pushboolean(L, ((isclear_fn)(g_srv_base + g_srv_rvas->proxies.pf_is_clear_cpp))(
                         pf, t1, t2, flags) ? 1 : 0);
  return 1;
}

static SjMsvcPtrVec g_srv_fereg_vec = { NULL, NULL, NULL, NULL };

static int sj_srv_sim_find_ents_reg_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(13,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_find_ents_reg(proxy,L);
  typedef void (*em_fereg_fn)(void *em, const float pos[3], float radius,
                              uint16_t reg_id, SjMsvcPtrVec *out_vec);
  ptrdiff_t nargs = L->top - L->base;
  uint8_t *sim, *em;
  float pos[3], radius;
  double reg_d;
  uint16_t reg_id;
  size_t count, i;
  int32_t guid_stack[256];
  int32_t *guids = guid_stack;
  int ents_idx, res_idx;

  if (nargs < 5 || !tvisnum(L->base + 0) || !tvisnum(L->base + 1) ||
      !tvisnum(L->base + 2) || !tvisnum(L->base + 3) || !tvisnum(L->base + 4)) {
    return g_srv_orig_find_ents_reg(proxy, L);
  }
  sim = *(uint8_t **)proxy;
  em  = sim ? *(uint8_t **)(sim + 0x78) : NULL;
  if (!em)
    return g_srv_orig_find_ents_reg(proxy, L);

  for(int a=0;a<5;a++) if (!isfinite(numV(L->base+a)) || fabs(numV(L->base+a))>1000000.)
    return g_srv_orig_find_ents_reg(proxy,L);
  pos[0] = (float)numV(L->base + 0);
  pos[1] = (float)numV(L->base + 1);
  pos[2] = (float)numV(L->base + 2);
  radius = (float)numV(L->base + 3);
  reg_d  = numV(L->base + 4);
  reg_id = (reg_d >= 0.0 && reg_d < 65536.0) ? (uint16_t)(int64_t)reg_d : 0xffffu;

  /* Reuse persistent vector buffer across calls (zero malloc/free per call!) */
  if (!g_srv_fereg_vec.begin && g_srv_vec_reserve)
    g_srv_vec_reserve(&g_srv_fereg_vec, 64);
  g_srv_fereg_vec.end = g_srv_fereg_vec.begin;

  ((em_fereg_fn)(g_srv_base + g_srv_rvas->proxies.em_find_ents_reg))(
      em, pos, radius, reg_id, &g_srv_fereg_vec);

  count = (g_srv_fereg_vec.begin && g_srv_fereg_vec.end > g_srv_fereg_vec.begin)
              ? (size_t)(g_srv_fereg_vec.end - g_srv_fereg_vec.begin)
              : 0;

  if (count>65536) return g_srv_orig_find_ents_reg(proxy,L);
  if (count>256) {
    guids=(int32_t*)malloc(count*sizeof(*guids));
    if (!guids) return g_srv_orig_find_ents_reg(proxy,L);
  }
  for (i=0;i<count;i++) {
    const uint8_t *ent=(const uint8_t*)g_srv_fereg_vec.begin[i];
    guids[i]=(int32_t)*(const uint32_t*)(ent+8);
  }
  lua_getfield(L,LUA_GLOBALSINDEX,"Ents");
  ents_idx=lua_gettop(L);
  if(!tvistab(L->top-1)) {
    lua_pop(L,1);
    if (guids!=guid_stack) free(guids);
    return g_srv_orig_find_ents_reg(proxy,L);
  }
  lua_createtable(L,(int)count,0);
  res_idx=lua_gettop(L);
  const GCtab *source=tabV(L->top-2);
  GCtab *result=tabV(L->top-1);
  int dest=1;
  if (!tabref(source->metatable) && result->asize>count &&
      !fl_requires_barrier(G(L),obj2gco(result))) {
    TValue *array=tvref(result->array);
    for(i=0;i<count;i++) {
      cTValue *v=sj_lj_tab_getu32_fast(source,(uint32_t)guids[i]);
      if (v && !tvisnil(v)) array[dest++].u64=v->u64;
    }
    ++fl_registered_fast;
  } else {
    for(i=0;i<count;i++) {
      lua_rawgeti(L,ents_idx,guids[i]);
      if (!lua_isnil(L,-1)) lua_rawseti(L,res_idx,dest++);
      else lua_pop(L,1);
    }
  }
  if(guids!=guid_stack) free(guids);
  lua_remove(L, ents_idx);
  return 1;
}

static int sj_srv_install_opt13_proxies(void)
{
  static const uint8_t sig_any[16] = {
    0x40, 0x56, 0x57, 0x41, 0x55, 0x48, 0x83, 0xec,
    0x40, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x49, 0x08
  };
  static const uint8_t sig_all[16] = {
    0x40, 0x56, 0x57, 0x41, 0x54, 0x48, 0x83, 0xec,
    0x40, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x49, 0x08
  };
  static const uint8_t sig_cm[16] = {
    0x48, 0x89, 0x6c, 0x24, 0x20, 0x56, 0x48, 0x83,
    0xec, 0x20, 0x48, 0x8b, 0xf2, 0x48, 0x8b, 0xe9
  };
  static const uint8_t sig_sp[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x56, 0x48, 0x83,
    0xec, 0x20, 0x48, 0x8b, 0xd9, 0x48, 0x8b, 0x49
  };
  static const uint8_t sig_sp_cpp[8] = {
    0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74
  };
  static const uint8_t sig_pf[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x10, 0x48,
    0x89, 0x70, 0x18, 0x57, 0x48, 0x81, 0xec, 0xb0
  };
  static const uint8_t sig_w2t[8] = {
    0x48, 0x8b, 0x41, 0x20, 0xf3, 0x0f, 0x10, 0x25
  };
  static const uint8_t sig_pfc[8] = {
    0x4c, 0x89, 0x4c, 0x24, 0x20, 0x48, 0x89, 0x4c
  };
  static const uint8_t sig_fer[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x57, 0x48, 0x81, 0xec, 0x80, 0x00
  };
  static const uint8_t sig_emfer[8] = {
    0x40, 0x57, 0x48, 0x83, 0xec, 0x60, 0x0f, 0xb7
  };
  uintptr_t orig = 0;
  int n = 0;

  if (sj_srv_install_detour(g_srv_rvas->proxies.ent_has_any_tag, sig_any, sizeof(sig_any), 9,
                            (uintptr_t)sj_srv_ent_has_any_tag_hook, &orig,
                            "EntityProxy::HasAnyTag")) {
    g_srv_orig_has_any_tag = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_install_detour(g_srv_rvas->proxies.ent_has_all_tags, sig_all, sizeof(sig_all), 9,
                            (uintptr_t)sj_srv_ent_has_all_tags_hook, &orig,
                            "EntityProxy::HasAllTags")) {
    g_srv_orig_has_all_tags = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_install_detour(g_srv_rvas->proxies.phys_set_cmask_proxy, sig_cm, sizeof(sig_cm), 10,
                            (uintptr_t)sj_srv_phys_set_cmask_hook, &orig,
                            "PhysicsProxy::SetCollisionMask")) {
    g_srv_orig_set_cmask = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->proxies.ent_set_parent_cpp, sig_sp_cpp, 8, "cEntity::SetParent") &&
      sj_srv_install_detour(g_srv_rvas->proxies.ent_set_parent_proxy, sig_sp, sizeof(sig_sp), 10,
                            (uintptr_t)sj_srv_ent_set_parent_hook, &orig,
                            "EntityProxy::SetParent")) {
    g_srv_orig_set_parent = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->proxies.pf_world_to_tile, sig_w2t, 8, "cPF::WorldToTile") &&
      sj_srv_verify_bytes(g_srv_rvas->proxies.pf_is_clear_cpp, sig_pfc, 8, "cPF::IsClear") &&
      sj_srv_install_detour(g_srv_rvas->proxies.pf_is_clear_proxy, sig_pf, sizeof(sig_pf), 7,
                            (uintptr_t)sj_srv_pf_isclear_hook, &orig,
                            "PathfinderProxy::IsClear")) {
    g_srv_orig_pf_isclear = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->proxies.em_find_ents_reg, sig_emfer, 8, "cEM::FindEntsReg") &&
      sj_srv_install_detour(g_srv_rvas->proxies.sim_find_ents_reg, sig_fer, sizeof(sig_fer), 10,
                            (uintptr_t)sj_srv_sim_find_ents_reg_hook, &orig,
                            "SimProxy::FindEntities_Registered")) {
    g_srv_orig_find_ents_reg = (srv_proxy_mfn_t)orig;
    n++;
  }
  /* Opt 13 v2 (R30B Opt 73E): Fast zero-Lua-API TValue hooks (+3 -> 9 total) */
  {
    static const uint8_t sig_mtc[16] = {
      0x48,0x89,0x5c,0x24,0x10, 0x57, 0x48,0x83,0xec,0x40,
      0x48,0x8b,0xfa, 0x48,0x8b,0xd9
    };
    static const uint8_t sig_mtc_cpp[8] = {
      0x4c,0x8b,0x89,0xa0,0x01,0x00,0x00, 0xf3
    };
    static const uint8_t sig_mtxy[16] = {
      0x48,0x89,0x5c,0x24,0x10, 0x57, 0x48,0x83,0xec,0x30,
      0x48,0x8b,0xfa, 0x48,0x8b,0xd9
    };
    static const uint8_t sig_mtxy_cpp[8] = {
      0x48,0x8b,0x81,0xa0,0x01,0x00,0x00, 0xf3
    };
    static const uint8_t sig_taon[16] = {
      0x48,0x89,0x5c,0x24,0x08, 0x57, 0x48,0x83,0xec,0x20,
      0x48,0x8b,0xf9, 0xe8,0x00,0x00
    };
    static const uint8_t mask_taon[16] = {
      0xff,0xff,0xff,0xff,0xff, 0xff, 0xff,0xff,0xff,0xff,
      0xff,0xff,0xff, 0xff,0x00,0x00
    };
    if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tcoords, sig_mtc_cpp, 8, "Map::GetTileCoords_cpp") &&
        sj_srv_install_detour(g_srv_rvas->proxies.map_get_tcoords_proxy, sig_mtc, sizeof(sig_mtc), 10,
                              (uintptr_t)sj_srv_map_get_tcoords_hook, &orig,
                              "MapProxy::GetTileCoordsAtPoint")) {
      g_srv_orig_map_tcoords = (srv_proxy_mfn_t)orig;
      n++;
    }
    if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_txy, sig_mtxy_cpp, 8, "Map::GetTileXY_cpp") &&
        sj_srv_install_detour(g_srv_rvas->proxies.map_get_txy_proxy, sig_mtxy, sizeof(sig_mtxy), 10,
                              (uintptr_t)sj_srv_map_get_txy_hook, &orig,
                              "MapProxy::GetTileXYAtPoint")) {
      g_srv_orig_map_txy = (srv_proxy_mfn_t)orig;
      n++;
    }
    if (sj_srv_install_detour_masked(g_srv_rvas->proxies.lua_toarrayornil, sig_taon, mask_taon,
                                     sizeof(sig_taon), 10,
                                     (uintptr_t)sj_srv_toarrayornil_hook, &orig,
                                     "toarrayornil")) {
      fl_stock_array=(lua_CFunction)orig;
      n++;
    }
  }
  return n;
}

/* =========================================================================
** Opt 14: Connection_RM3::SendSerializeIfChanged 11-Class Clean-Entity Skip
** ========================================================================= */

SJ_SRV_API int sj_srv_rm3_comp_is_clean(const uint8_t *comp, uintptr_t exe_base)
{
  void *const *vtbl;
  uintptr_t v_rva;
  if (!comp)
    return 1;
  vtbl = *(void *const *const *)comp;
  if (!vtbl)
    return 0;
  /* Non-networked component: vtbl[+0x80] != GetNetworkInterface_This (0x22b070) */
  if (vtbl[0x80 / sizeof(void *)] != (void *)(exe_base + g_srv_rvas->rm3.comp_getnet_this))
    return 1;
  if ((uintptr_t)vtbl < exe_base)
    return 0;
  v_rva = (uintptr_t)vtbl - exe_base;

  {
    const SjWin64Rvas_Rm3 *rm3 = &g_srv_rvas->rm3;
    if (v_rva == rm3->vtbl_comp_transform)
      return (*(const uint16_t *)(comp + 0x1ba) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_animstate)
      return (*(const uint32_t *)(comp + 0xa0) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_physics)
      return (*(const uint16_t *)(comp + FL_PH_NET_DIRTY) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_light)
      return (comp[0x38] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_minimap)
      return (comp[0x3a] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_dynshadow || v_rva == rm3->vtbl_comp_dynshadow2)
      return (comp[0x2a] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_follower)
      return ((comp[0x20] & 0x02u) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_soundemit) {
      const uint8_t *p80 = *(const uint8_t *const *)(comp + 0x80);
      if (p80 && *(void *const *)(p80 + 0x08) == *(void *const *)(p80 + 0x10) &&
          comp[0x7b] == 0u)
        return 1;
      return 0;
    }
    if (v_rva == rm3->vtbl_comp_lightwatch)
      return (comp[0x4d] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_mapexpl)
      return (comp[0x110] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_shardcli)
      return 0;
    return 0;
  }
}

SJ_SRV_API int sj_srv_rm3_send_serialize_decide(int is_netcomp_vtbl, int has_net_id,
                                                int force_send, int is_initial,
                                                int nm_is_client, int ent_invalid,
                                                uint32_t last_mode, uint32_t bs_bits,
                                                int all_clean)
{
  if (!is_netcomp_vtbl || !has_net_id || force_send || is_initial ||
      nm_is_client || ent_invalid)
    return 0;
  if (last_mode == 2u && bs_bits == 0u)
    return 1;
  if (last_mode == 0u && bs_bits == 0u && all_clean)
    return 2;
  return 0;
}

/* Opt 14 v3: Zero-virtual-call inlined PostSerialize for 10/11 networked
   component classes (exact Build 768513 Win64 MSVC disassembly match).
   Returns 1 if handled inline, 0 to call stock vtbl[0x80]/vtbl[0xa8]. */
SJ_SRV_API int sj_srv_rm3_comp_postser_inline(uint8_t *comp, uintptr_t exe_base)
{
  void *const *vtbl;
  uintptr_t v_rva;
  if (!comp)
    return 0;
  vtbl = *(void *const *const *)comp;
  if (!vtbl)
    return 0;
  if (vtbl[0x80 / sizeof(void *)] == (void *)(exe_base + g_srv_rvas->rm3.comp_getnet_null))
    return 1;
  if ((uintptr_t)vtbl < exe_base)
    return 0;
  v_rva = (uintptr_t)vtbl - exe_base;

  {
    const SjWin64Rvas_Rm3 *rm3 = &g_srv_rvas->rm3;
    if (v_rva == rm3->vtbl_comp_transform) {
      uint16_t d;
      if (*(void *const *)(comp + 0x30) != NULL)
        return 0;
      d = *(const uint16_t *)(comp + 0x1ba);
      if (d != 0u) {
        *(uint16_t *)(comp + 0x1b8) |= (uint16_t)(d & 0xef9fu);
        *(uint16_t *)(comp + 0x1ba) = 0u;
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_animstate) {
      uint32_t d = *(const uint32_t *)(comp + 0xa0);
      uint32_t s = *(const uint32_t *)(comp + 0x9c);
      uint32_t r = ((d & 0x9efeffdfu) | s) ^ (d & 0x61010020u);
      if ((r & 4u) == 0u && comp[0x99] == 0u && *(const uint32_t *)(comp + 0x90) != 2u)
        r |= 4u;
      *(uint32_t *)(comp + 0x9c) = r;
      *(uint32_t *)(comp + 0xa0) = 0u;
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_physics) {
      uint16_t d = *(const uint16_t *)(comp + FL_PH_NET_DIRTY);
      if (d != 0u) {
        uint16_t s = *(const uint16_t *)(comp + FL_PH_NET_FLAGS);
        *(uint16_t *)(comp + FL_PH_NET_FLAGS) = (uint16_t)(((d & 0xfbfcu) | s) ^ (d & 0x0403u));
        *(uint16_t *)(comp + FL_PH_NET_DIRTY) = 0u;
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_soundemit) {
      uint8_t d = comp[0x7b];
      if (d != 0u) {
        comp[0x7b] = 0u;
        comp[0x7a] ^= (uint8_t)(d & 0x02u);
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_dynshadow || v_rva == rm3->vtbl_comp_dynshadow2) {
      uint8_t d = comp[0x2a];
      if (d != 0u) {
        comp[0x2a] = 0u;
        comp[0x29] = (uint8_t)(((d & 0xfeu) | comp[0x29]) ^ (d & 0x01u));
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_minimap) {
      uint8_t d = comp[0x3a];
      if (d != 0u) {
        comp[0x3a] = 0u;
        comp[0x39] = (uint8_t)(((d & 0xfcu) | comp[0x39]) ^ (d & 0x03u));
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_light) {
      uint8_t d = comp[0x38];
      if (d != 0u) {
        comp[0x38] = 0u;
        comp[0x37] = (uint8_t)(((d & 0xbcu) | comp[0x37]) ^ (d & 0x43u));
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_lightwatch) {
      uint8_t d = comp[0x4d];
      if (d != 0u) {
        comp[0x4d] = 0u;
        comp[0x4c] |= d;
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_follower) {
      comp[0x20] &= 0xfdu;
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_mapexpl)
      return 1;
    return 0;
  }
}

/* Opt 14 v3: Exact Uses32BitSize check (vtbl[+0x90] on MSVC).
   Returns 1 for MapExplorer (0x37b600), 0 for the other 10 classes (0x033b90),
   or -1 if unknown. */
SJ_SRV_API int sj_srv_rm3_comp_uses_u32_size(const uint8_t *comp, uintptr_t exe_base)
{
  void *const *vtbl;
  void *fn;
  if (!comp)
    return -1;
  vtbl = *(void *const *const *)comp;
  if (!vtbl)
    return -1;
  fn = vtbl[0x90 / sizeof(void *)];
  if (fn == (void *)(exe_base + g_srv_rvas->rm3.comp_uses32_false))
    return 0;
  if (fn == (void *)(exe_base + g_srv_rvas->rm3.comp_uses32_true))
    return 1;
  return -1;
}

/* Opt 14 v3: Write 16-bit or 32-bit length header at byte-aligned bit_ofs
   matching RakNet BitStream endianness (is_net_order==0 => big-endian). */
SJ_SRV_API void sj_srv_rm3_bs_write_len_hdr(uint8_t *buf, uint32_t bit_ofs,
                                            uint32_t len_bits, int is32,
                                            int is_net_order)
{
  uint8_t *p = buf + (bit_ofs >> 3);
  if (is32) {
    if (is_net_order) {
      p[0] = (uint8_t)(len_bits & 0xffu);
      p[1] = (uint8_t)((len_bits >> 8) & 0xffu);
      p[2] = (uint8_t)((len_bits >> 16) & 0xffu);
      p[3] = (uint8_t)((len_bits >> 24) & 0xffu);
    } else {
      p[0] = (uint8_t)((len_bits >> 24) & 0xffu);
      p[1] = (uint8_t)((len_bits >> 16) & 0xffu);
      p[2] = (uint8_t)((len_bits >> 8) & 0xffu);
      p[3] = (uint8_t)(len_bits & 0xffu);
    }
  } else {
    if (is_net_order) {
      p[0] = (uint8_t)(len_bits & 0xffu);
      p[1] = (uint8_t)((len_bits >> 8) & 0xffu);
    } else {
      p[0] = (uint8_t)((len_bits >> 8) & 0xffu);
      p[1] = (uint8_t)(len_bits & 0xffu);
    }
  }
}

typedef int (*srv_rm3_sendser_fn)(void *conn, void *lsr, void *sp, uint64_t cur_time,
                                  uint8_t force_send, void *world, uint64_t cur_tick);
typedef int (*srv_netcomp_ser_fn)(void *rep, void *sp);
typedef void (*srv_netcomp_postser_fn)(void *rep);
static srv_rm3_sendser_fn     g_srv_orig_rm3_sendser  = NULL;
static srv_netcomp_ser_fn     g_srv_orig_nc_serialize = NULL;
static srv_netcomp_postser_fn g_srv_orig_nc_postser   = NULL;

static inline void sj_srv_bs_write_aligned_zeros(uint8_t *bs, uint32_t nbytes)
{
  typedef void (*bs_write_bits_fn)(void *bs, const uint8_t *in, uint32_t bits, uint8_t right_align);
  static const uint8_t k_zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t bits = (*(uint32_t *)(bs + 0x00) + 7u) & ~7u;
  uint32_t alloc = *(const uint32_t *)(bs + 0x04);
  uint8_t *data = *(uint8_t **)(bs + 0x10);
  uint32_t nbits = nbytes << 3;
  *(uint32_t *)(bs + 0x00) = bits;
  if (data && bits + nbits <= alloc) {
    uint8_t *dst = data + (bits >> 3);
    dst[0] = 0u;
    dst[1] = 0u;
    if (nbytes == 4u) {
      dst[2] = 0u;
      dst[3] = 0u;
    }
    *(uint32_t *)(bs + 0x00) = bits + nbits;
  } else {
    ((bs_write_bits_fn)(g_srv_base + g_srv_rvas->rm3.bs_write_bits))(bs, k_zeros, nbits, 1u);
  }
}

/* Opt 14 v4: RM3 Full Pipeline pure kernels */
static int g_srv_rm3_full_enabled = 0;

/* Stock Win64 cEntity (without Linux Opt 10 MarkDirty hook) relies on
   ent[0x1c1] bit 1 (0x02) staying armed across ticks so cEntity::SerializeNetVars
   scans mNetVars (size at ent+0x1b8). An entity's header/NetVars section is
   guaranteed to emit 0 bits on incremental sync iff tags are clean, non-NetVar
   dirty bits (0xfc) are 0, and either bit 1 (0x02) is 0 or nv_count == 0. */
SJ_SRV_API int sj_srv_rm3_ent_header_is_clean(uint8_t tag_dirty,
                                              uint8_t ent_flags,
                                              uint64_t nv_count)
{
  if (tag_dirty != 0u) return 0;
  if ((ent_flags & 0xfcu) != 0u) return 0;
  if ((ent_flags & 0x02u) != 0u && nv_count != 0ULL) return 0;
  return 1;
}

/* Stock Win64 cEntity::PostSerialize (0x1025f0) reduces strictly to
   `ent[0x1c1] = 0x02u` (leaving ent[0x1c0] unchanged and skipping the mNetVars
   RB-tree walk) iff tags are clean, all non-bit-1 flags (0xfd, including bit 0)
   are 0, and either bit 1 (0x02) is 0 or nv_count == 0.
   CRITICAL: Any caller skipping stock cEntity::PostSerialize MUST still write
   `ent[0x1c1] = 0x02u` (matching 0x1027d6) so future NetVar updates replicate! */
SJ_SRV_API int sj_srv_rm3_ent_postser_rearm_only(uint8_t tag_dirty,
                                                 uint8_t ent_flags,
                                                 uint64_t nv_count)
{
  if (tag_dirty != 0u) return 0;
  if ((ent_flags & 0xfdu) != 0u) return 0;
  if ((ent_flags & 0x02u) != 0u && nv_count != 0ULL) return 0;
  return 1;
}

SJ_SRV_API int sj_srv_rm3_postser_can_skip_clean(uint32_t last_mode,
                                                 uint32_t bs_bits,
                                                 uint8_t tag_dirty,
                                                 uint8_t nv_ever_dirty)
{
  return (last_mode == 2u && bs_bits == 0u &&
          tag_dirty == 0u && nv_ever_dirty == 0u) ? 1 : 0;
}

static inline void sj_srv_bs_buf_write_bit(uint8_t *buf, uint32_t *bit_pos, int bit)
{
  uint32_t bp = *bit_pos;
  uint32_t byte_i = bp >> 3;
  uint32_t bit_mod = bp & 7u;
  if (bit_mod == 0u)
    buf[byte_i] = 0u;
  if (bit)
    buf[byte_i] |= (uint8_t)(0x80u >> bit_mod);
  *bit_pos = bp + 1u;
}

static inline void sj_srv_bs_buf_write_bits_u8_ra(uint8_t *buf, uint32_t *bit_pos,
                                                  uint8_t val, uint32_t nbits)
{
  uint32_t k;
  for (k = 0u; k < nbits; k++) {
    uint32_t shift = (nbits - 1u) - k;
    sj_srv_bs_buf_write_bit(buf, bit_pos, (int)((val >> shift) & 1u));
  }
}

static inline void sj_srv_bs_buf_write_u32_wire(uint8_t *buf, uint32_t *bit_pos,
                                                uint32_t val, int is_net_order)
{
  uint32_t w = is_net_order ? val : __builtin_bswap32(val);
  uint32_t bp = *bit_pos;
  uint32_t byte_i = bp >> 3;
  uint32_t bit_mod = bp & 7u;
  if (bit_mod == 0u) {
    memcpy(buf + byte_i, &w, 4u);
    *bit_pos = bp + 32u;
  } else {
    const uint8_t *sb = (const uint8_t *)&w;
    uint32_t rshift = bit_mod;
    uint32_t lshift = 8u - bit_mod;
    buf[byte_i + 0u] |= (uint8_t)(sb[0] >> rshift);
    buf[byte_i + 1u]  = (uint8_t)((sb[0] << lshift) | (sb[1] >> rshift));
    buf[byte_i + 2u]  = (uint8_t)((sb[1] << lshift) | (sb[2] >> rshift));
    buf[byte_i + 3u]  = (uint8_t)((sb[2] << lshift) | (sb[3] >> rshift));
    buf[byte_i + 4u]  = (uint8_t)(sb[3] << lshift);
    *bit_pos = bp + 32u;
  }
}

SJ_SRV_API int sj_srv_ent_serialize_tags_encode(const uint32_t *cur, uint32_t n_cur,
                                                const uint32_t *prev, uint32_t n_prev,
                                                int has_prev_vec, uint8_t dirty_flag,
                                                uint8_t ever_tags_bit, uint8_t full_sync,
                                                int is_net_order, uint8_t *out_buf,
                                                uint32_t out_cap_bits, uint32_t *io_bit_pos)
{
  uint32_t bp;
  if (!out_buf || !io_bit_pos)
    return -1;
  bp = *io_bit_pos;

  if ((ever_tags_bit == 0u || full_sync == 0u) && dirty_flag == 0u) {
    if (bp + 3u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    *io_bit_pos = bp;
    return 0;
  }
  if (n_cur > 63u || n_prev > 63u)
    return -1;

  if (!has_prev_vec || n_prev == 0u) {
    if (n_cur == 0u) {
      if (full_sync) {
        if (bp + 2u > out_cap_bits) return -1;
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
        *io_bit_pos = bp;
        return 1;
      } else {
        if (bp + 3u > out_cap_bits) return -1;
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        *io_bit_pos = bp;
        return 0;
      }
    }
    {
      uint32_t i;
      if (bp + 8u + n_cur * 32u > out_cap_bits) return -1;
      sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
      sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
      sj_srv_bs_buf_write_bits_u8_ra(out_buf, &bp, (uint8_t)n_cur, 6u);
      for (i = 0u; i < n_cur; i++)
        sj_srv_bs_buf_write_u32_wire(out_buf, &bp, cur[i], is_net_order);
      *io_bit_pos = bp;
      return 1;
    }
  }

  if (n_cur == 0u) {
    if (bp + 2u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    *io_bit_pos = bp;
    return 1;
  }

  if (full_sync) {
    uint32_t i;
    if (bp + 8u + n_cur * 32u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bits_u8_ra(out_buf, &bp, (uint8_t)n_cur, 6u);
    for (i = 0u; i < n_cur; i++)
      sj_srv_bs_buf_write_u32_wire(out_buf, &bp, cur[i], is_net_order);
    *io_bit_pos = bp;
    return 1;
  }

  {
    uint32_t out_tags[64];
    uint32_t n_out = 0u, ic = 0u, ip = 0u, k;
    while (ic < n_cur) {
      if (ip < n_prev && cur[ic] >= prev[ip]) {
        if (cur[ic] == prev[ip]) ic++;
        ip++;
      } else {
        out_tags[n_out++] = cur[ic++];
      }
    }
    if (n_out < n_cur) {
      ic = 0u; ip = 0u;
      while (ic < n_cur && ip < n_prev) {
        if (cur[ic] < prev[ip]) ic++;
        else if (cur[ic] > prev[ip]) ip++;
        else { out_tags[n_out++] = cur[ic++]; ip++; }
      }
    }
    if (bp + 8u + n_out * 32u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bits_u8_ra(out_buf, &bp, (uint8_t)n_out, 6u);
    for (k = 0u; k < n_out; k++)
      sj_srv_bs_buf_write_u32_wire(out_buf, &bp, out_tags[k], is_net_order);
    *io_bit_pos = bp;
    return 1;
  }
}

SJ_SRV_API int sj_srv_bs_fast_copy_reset(uint8_t *dst_data, uint32_t dst_alloc_bits,
                                         uint32_t *dst_bits_used, uint32_t *dst_read_off,
                                         const uint8_t *src_data, uint32_t src_bits_used,
                                         uint32_t *src_read_off)
{
  uint32_t nbytes;
  if (!dst_data || !dst_bits_used || !dst_read_off || !src_read_off)
    return 0;
  if (*dst_bits_used != 0u || *src_read_off != 0u)
    return 0;
  if (src_bits_used == 0u)
    return 1;
  if (!src_data || src_bits_used > dst_alloc_bits)
    return 0;
  nbytes = (src_bits_used + 7u) >> 3;
  memcpy(dst_data, src_data, nbytes);
  if ((src_bits_used & 7u) != 0u) {
    uint8_t mask = (uint8_t)(0xffu << (8u - (src_bits_used & 7u)));
    dst_data[nbytes - 1u] &= mask;
  }
  *dst_bits_used = src_bits_used;
  *src_read_off = src_bits_used;
  return 1;
}

typedef uint8_t (*srv_ent_ser_tags_fn)(void *ent, void *bs, uint8_t full_sync);
static srv_ent_ser_tags_fn g_srv_orig_ent_ser_tags = NULL;

static uint8_t sj_srv_ent_serialize_tags_hook(void *ent_ptr, void *bs_ptr, uint8_t full_sync)
{
  typedef void (*bs_realloc_fn)(void *bs, uint32_t bits_to_write);
  uint8_t *ent = (uint8_t *)ent_ptr;
  uint8_t *bs = (uint8_t *)bs_ptr;
  const SjMsvcTagSet *ts;
  const uint8_t *prev_vec;
  const uint32_t *prev_beg = NULL;
  uint32_t n_cur, n_prev = 0u, bits_used, alloc_bits, need_bits;
  int has_prev_vec = 0, is_net_order, res;

  if (sj_srv_is_pure_client() || !ent || !bs ||
      (*(const uint32_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_guard) & 1u) == 0u)
    return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);

  ts = (const SjMsvcTagSet *)(ent + 0x150);
  n_cur = ts->count;
  if (n_cur > 63u)
    return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);

  prev_vec = *(const uint8_t *const *)(ent + 0x1a0);
  if (prev_vec != NULL) {
    /* MSVC SjMsvcPtrVec layout: begin @ +0x08, end @ +0x10 */
    const uint32_t *pb = *(const uint32_t *const *)(prev_vec + 0x08);
    const uint32_t *pe = *(const uint32_t *const *)(prev_vec + 0x10);
    has_prev_vec = 1;
    if (pb && pe >= pb) {
      size_t diff = (size_t)(pe - pb);
      if (diff > 63u)
        return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);
      prev_beg = pb;
      n_prev = (uint32_t)diff;
    }
  }

  bits_used = *(const uint32_t *)(bs + 0x00);
  alloc_bits = *(const uint32_t *)(bs + 0x04);
  need_bits = 8u + n_cur * 32u;
  if (bits_used + need_bits > alloc_bits) {
    ((bs_realloc_fn)(g_srv_base + g_srv_rvas->rm3.bs_add_bits_realloc))(bs, need_bits);
    alloc_bits = *(const uint32_t *)(bs + 0x04);
  }
  is_net_order = (*(const uint8_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_flag) != 0u) ? 1 : 0;
  res = sj_srv_ent_serialize_tags_encode(
      ts->data, n_cur, prev_beg, n_prev, has_prev_vec,
      ent[0x198], (uint8_t)(ent[0x1c0] & 1u), full_sync, is_net_order,
      *(uint8_t **)(bs + 0x10), alloc_bits, &bits_used);
  if (res < 0)
    return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);
  /* Match stock 0x101374: clear dirty flag when both cur and prev are empty. */
  if (n_cur == 0u && (!has_prev_vec || n_prev == 0u) &&
      !(((ent[0x1c0] & 1u) == 0u || full_sync == 0u) && ent[0x198] == 0u)) {
    ent[0x198] = 0u;
  }
  *(uint32_t *)(bs + 0x00) = bits_used;
  return (uint8_t)res;
}

static void sj_srv_bs_write_bs_fast(void *dst_ptr, void *src_ptr)
{
  typedef void (*bs_write_bs_fn)(void *dst, void *src);
  if (dst_ptr && src_ptr) {
    uint8_t *dst = (uint8_t *)dst_ptr;
    uint8_t *src = (uint8_t *)src_ptr;
    if (sj_srv_bs_fast_copy_reset(*(uint8_t **)(dst + 0x10),
                                  *(const uint32_t *)(dst + 0x04),
                                  (uint32_t *)(dst + 0x00),
                                  (uint32_t *)(dst + 0x08),
                                  *(const uint8_t *const *)(src + 0x10),
                                  *(const uint32_t *)(src + 0x00),
                                  (uint32_t *)(src + 0x08))) {
      return;
    }
  }
  ((bs_write_bs_fn)(g_srv_base + g_srv_rvas->rm3.bs_write_bs))(dst_ptr, src_ptr);
}

static int sj_srv_netcomp_serialize_hook(void *rep_ptr, void *sp_ptr)
{
  typedef void (*ent_ser_fn)(void *ent, void *bs, uint8_t full_sync);
  typedef void *(*comp_getnet_fn)(void *comp);
  typedef uint8_t (*comp_uses32_fn)(void *net_if);
  typedef void (*comp_ser_fn)(void *net_if, void *bs, uint8_t full_sync);
  typedef void (*bs_write_bits_fn)(void *bs, const uint8_t *in, uint32_t bits, uint8_t right_align);
  uint8_t *rep = (uint8_t *)rep_ptr;
  uint8_t *sp = (uint8_t *)sp_ptr;
  const uint8_t *nm;
  uint8_t *ent, *bs;
  int is_net_order, is_initial;
  uint32_t last_nonzero_bits = 0u;
  uint8_t pending_hdrs[32];
  uint32_t n_pending = 0u;
  void **cbeg, **cend;

  if (sj_srv_is_pure_client() || !rep || !sp)
    return g_srv_orig_nc_serialize(rep_ptr, sp_ptr);

  /* Opt 14 v4: Accelerate BOTH incremental sync AND initial full-sync (whenLastSerialized == 0). */
  is_initial = (*(const uint64_t *)(sp + 0x150) == 0ULL) ? 1 : 0;
  if ((is_initial && !g_srv_rm3_full_enabled) ||
      *(const uint32_t *)(rep + 0x2e8) != 0u ||
      *(const uint32_t *)(rep + 0x1c8) != 0u ||
      (*(const uint32_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_guard) & 1u) == 0u) {
    return g_srv_orig_nc_serialize(rep_ptr, sp_ptr);
  }

  nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  if (!nm || nm[0x308] != 0u)
    return 5; /* RM3SR_DO_NOT_SERIALIZE */

  ent = *(uint8_t **)(rep - 0x08);
  if (!ent)
    return g_srv_orig_nc_serialize(rep_ptr, sp_ptr);

  is_net_order = (*(const uint8_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_flag) != 0u) ? 1 : 0;
  bs = rep + 0x1c8;
  *(uint32_t *)(rep + 0x2e8) = is_initial ? 1u : 2u; /* 1=initial, 2=incremental */

  /* 1. Entity tags & NetVars section (16-bit header). */
  if (!is_initial &&
      sj_srv_rm3_ent_header_is_clean(ent[0x198], ent[0x1c1],
                                     *(const uint64_t *)(ent + 0x1b8))) {
    pending_hdrs[n_pending++] = 0u;
  } else {
    uint32_t hdr_pos = 0u, bits_before, bits_after;
    sj_srv_bs_write_aligned_zeros(bs, 2u);
    bits_before = *(const uint32_t *)(bs + 0x00);
    ((ent_ser_fn)(g_srv_base + g_srv_rvas->rm3.ent_serialize_fn))(ent, bs, (uint8_t)is_initial);
    bits_after = *(const uint32_t *)(bs + 0x00);
    if (bits_after != bits_before) {
      uint32_t delta = bits_after - bits_before;
      if (delta <= 0xffffu) {
        sj_srv_rm3_bs_write_len_hdr(*(uint8_t **)(bs + 0x10), hdr_pos, delta, 0, is_net_order);
        last_nonzero_bits = bits_after;
      } else {
        *(uint32_t *)(bs + 0x00) = bits_before;
      }
    }
  }

  /* 2. Component loop: skip non-networked, defer clean networked headers (incremental only),
        serialize dirty/initial networked components with inline length backpatch. */
  cbeg = *(void ***)(ent + 0x100);
  cend = *(void ***)(ent + 0x108);
  for (; cbeg < cend; cbeg++) {
    uint8_t *comp = (uint8_t *)(*cbeg);
    void *const *vtbl = *(void *const *const *)comp;
    void *getnet = vtbl[0x80 / sizeof(void *)];
    if (getnet == (void *)(g_srv_base + g_srv_rvas->rm3.comp_getnet_null))
      continue;
    if (!is_initial && sj_srv_rm3_comp_is_clean(comp, g_srv_base)) {
      int u32 = sj_srv_rm3_comp_uses_u32_size(comp, g_srv_base);
      if (u32 >= 0) {
        if (n_pending == sizeof(pending_hdrs)) {
          uint32_t k;
          for (k = 0u; k < n_pending; k++)
            sj_srv_bs_write_aligned_zeros(bs, pending_hdrs[k] ? 4u : 2u);
          n_pending = 0u;
        }
        pending_hdrs[n_pending++] = (uint8_t)u32;
        continue;
      }
    }
    {
      uint8_t *net_if = (getnet == (void *)(g_srv_base + g_srv_rvas->rm3.comp_getnet_this))
          ? comp
          : (uint8_t *)((comp_getnet_fn)getnet)(comp);
      if (!net_if)
        continue;
      {
        uint32_t k;
        for (k = 0u; k < n_pending; k++)
          sj_srv_bs_write_aligned_zeros(bs, pending_hdrs[k] ? 4u : 2u);
        n_pending = 0u;
      }
      {
        void *const *nvtbl = *(void *const *const *)net_if;
        void *u32_fn = nvtbl[0x90 / sizeof(void *)];
        int is32;
        uint32_t hdr_pos, bits_before, bits_after;
        if (u32_fn == (void *)(g_srv_base + g_srv_rvas->rm3.comp_uses32_false))
          is32 = 0;
        else if (u32_fn == (void *)(g_srv_base + g_srv_rvas->rm3.comp_uses32_true))
          is32 = 1;
        else
          is32 = (((comp_uses32_fn)u32_fn)(net_if) != 0u) ? 1 : 0;
        hdr_pos = (*(const uint32_t *)(bs + 0x00) + 7u) & ~7u;
        sj_srv_bs_write_aligned_zeros(bs, is32 ? 4u : 2u);
        bits_before = *(const uint32_t *)(bs + 0x00);
        ((comp_ser_fn)nvtbl[0x98 / sizeof(void *)])(net_if, bs, (uint8_t)is_initial);
        bits_after = *(const uint32_t *)(bs + 0x00);
        if (bits_after != bits_before) {
          uint32_t delta = bits_after - bits_before;
          if (!is32 && delta > 0xffffu) {
            *(uint32_t *)(bs + 0x00) = bits_before;
          } else {
            sj_srv_rm3_bs_write_len_hdr(*(uint8_t **)(bs + 0x10), hdr_pos,
                                        delta, is32, is_net_order);
            last_nonzero_bits = bits_after;
          }
        }
      }
    }
  }

  /* 3. Trim all trailing zero-length headers (pending_hdrs never written!). */
  *(uint32_t *)(bs + 0x00) = last_nonzero_bits;
  if (last_nonzero_bits == 0u)
    return 5; /* RM3SR_DO_NOT_SERIALIZE */

  /* Copy cached BitStream into sp->outputBitstream[0] (exact match 0x09dbca). */
  ((bs_write_bits_fn)(g_srv_base + g_srv_rvas->rm3.bs_write_bits))(
      sp, *(const uint8_t *const *)(bs + 0x10), last_nonzero_bits, 0u);
  *(uint32_t *)(sp + 0x134) = 3u;
  *(uint32_t *)(sp + 0x13c) = 0u;
  return 1;
}

static void sj_srv_netcomp_postser_hook(void *rep_ptr)
{
  typedef void *(*comp_getnet_fn)(void *comp);
  typedef void (*comp_postser_fn)(void *net_if);
  typedef void (*ent_postser_fn)(void *ent);
  uint8_t *rep = (uint8_t *)rep_ptr;
  const uint8_t *nm;
  uint8_t *ent;

  if (sj_srv_is_pure_client() || !rep) {
    g_srv_orig_nc_postser(rep_ptr);
    return;
  }
  nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  if (!nm || nm[0x308] != 0u)
    return;
  ent = *(uint8_t **)(rep - 0x08);
  if (!ent || ent[0x20c] != 0u)
    return;
  /* Opt 14 v4: O(1) clean PostSerialize skip when incremental sync wrote 0 bits
     and entity tags/NetVars only need the stock 0x1c1=0x02 re-arm. */
  {
    int ent_rearm_only = sj_srv_rm3_ent_postser_rearm_only(
        ent[0x198], ent[0x1c1], *(const uint64_t *)(ent + 0x1b8));
    if (g_srv_rm3_full_enabled &&
        sj_srv_rm3_postser_can_skip_clean(*(const uint32_t *)(rep + 0x2e8),
                                          *(const uint32_t *)(rep + 0x1c8),
                                          ent[0x198], ent_rearm_only ? 0u : 1u)) {
      ent[0x1c1] = 0x02u; /* Match stock cEntity::PostSerialize (0x1027d6) re-arm! */
      *(uint32_t *)(rep + 0x2e8) = 0u;
      *(uint32_t *)(rep + 0x1c8) = 0u;
      *(uint32_t *)(rep + 0x1d0) = 0u;
      return;
    }
    {
      void **cbeg = *(void ***)(ent + 0x100);
      void **cend = *(void ***)(ent + 0x108);
      for (; cbeg < cend; cbeg++) {
        uint8_t *comp = (uint8_t *)(*cbeg);
        if (sj_srv_rm3_comp_postser_inline(comp, g_srv_base))
          continue;
        {
          void *const *vtbl = *(void *const *const *)comp;
          void *net_if = ((comp_getnet_fn)vtbl[0x80 / sizeof(void *)])(comp);
          if (net_if) {
            void *const *nvtbl = *(void *const *const *)net_if;
            ((comp_postser_fn)nvtbl[0xa8 / sizeof(void *)])(net_if);
          }
        }
      }
    }
    if (!g_srv_rm3_full_enabled || !ent_rearm_only) {
      ((ent_postser_fn)(g_srv_base + g_srv_rvas->rm3.ent_postser_fn))(ent);
    } else {
      ent[0x1c1] = 0x02u; /* Match stock cEntity::PostSerialize (0x1027d6) re-arm! */
    }
  }
  if (*(const uint32_t *)(rep + 0x2e8) != 0u) {
    *(uint32_t *)(rep + 0x2e8) = 0u;
    /* Inline BitStream::Reset (0x325bc0): numberOfBitsUsed=0, readOffset=0 */
    *(uint32_t *)(rep + 0x1c8) = 0u;
    *(uint32_t *)(rep + 0x1d0) = 0u;
  }
}

/* Opt 31 (Opt 75C): RM3::Update dirty-only alreadyPreSerialized reset state */
#ifndef SJ_SRV_RM3_PRESER_MAX
#define SJ_SRV_RM3_PRESER_MAX 4096u
typedef struct SjSrvRm3PreSerState {
  uint8_t *dirty[SJ_SRV_RM3_PRESER_MAX];
  uint32_t count;
  uint8_t  any_serialized;
  uint8_t  overflow;
} SjSrvRm3PreSerState;
#endif

static SjSrvRm3PreSerState g_srv_rm3_preser;
static void *g_srv_rm3_preser_last_world = NULL;

static void sj_srv_rm3_preser_on_reset(void)
{
  g_srv_rm3_preser.count = 0u;
  g_srv_rm3_preser.any_serialized = 1u;
  g_srv_rm3_preser.overflow = 1u;
  g_srv_rm3_preser_last_world = NULL;
}

SJ_SRV_API void sj_srv_rm3_preser_mark_dirty(SjSrvRm3PreSerState *st, uint8_t *replica)
{
  if (!st || !replica) return;
  st->any_serialized = 1u;
  if (st->overflow) return;
  if (st->count < SJ_SRV_RM3_PRESER_MAX)
    st->dirty[st->count++] = replica;
  else
    st->overflow = 1u;
}

SJ_SRV_API void sj_srv_rm3_preser_on_deref(SjSrvRm3PreSerState *st, const void *replica)
{
  uint32_t i;
  if (!st || !replica || !st->any_serialized || st->count == 0u)
    return;
  for (i = 0u; i < st->count; i++) {
    if ((const void *)st->dirty[i] == replica)
      st->dirty[i] = NULL;
  }
}

SJ_SRV_API int sj_srv_rm3_preser_reset_tick(SjSrvRm3PreSerState *st,
                                            void *const *all_replicas,
                                            uint32_t all_count)
{
  uint32_t i;
  if (!st || !st->any_serialized)
    return 0; /* O(1) instant skip: nothing serialized last tick! */
  if (!st->overflow) {
    for (i = 0u; i < st->count; i++) {
      uint8_t *r = st->dirty[i];
      if (r) r[0x178] = 0u;
    }
    st->count = 0u;
    st->any_serialized = 0u;
    return 1; /* Dirty-only O(D) clear! */
  }
  if (all_replicas) {
    for (i = 0u; i < all_count; i++) {
      uint8_t *r = (uint8_t *)all_replicas[i];
      if (r) r[0x178] = 0u;
    }
  }
  st->count = 0u;
  st->any_serialized = 0u;
  st->overflow = 0u;
  return 2; /* Stock fallback clear on >4096 overflow */
}

static void sj_srv_rm3_preser_entry(void *world)
{
  if (sj_srv_is_pure_client()) {
    /* On pure client, perform the stock clear loop and reset host tracking. */
    if (world) {
      void *const *arr = *(void *const *const *)((const uint8_t *)world + 0x10);
      uint32_t cnt     = *(const uint32_t *)((const uint8_t *)world + 0x18);
      if (arr) {
        uint32_t i;
        for (i = 0u; i < cnt; i++) {
          uint8_t *r = (uint8_t *)arr[i];
          if (r) r[0x178] = 0u;
        }
      }
    }
    g_srv_rm3_preser.count = 0u;
    g_srv_rm3_preser.any_serialized = 0u;
    g_srv_rm3_preser.overflow = 0u;
    g_srv_rm3_preser_last_world = NULL;
    return;
  }
  if (__builtin_expect(g_srv_rm3_preser_last_world != NULL &&
                       g_srv_rm3_preser_last_world != world, 0)) {
    g_srv_rm3_preser.count = 0u;
    g_srv_rm3_preser.any_serialized = 1u;
    g_srv_rm3_preser.overflow = 1u;
  }
  g_srv_rm3_preser_last_world = world;
  if (!g_srv_rm3_preser.any_serialized)
    return;
  if (world) {
    void *const *arr = *(void *const *const *)((const uint8_t *)world + 0x10);
    uint32_t cnt     = *(const uint32_t *)((const uint8_t *)world + 0x18);
    (void)sj_srv_rm3_preser_reset_tick(&g_srv_rm3_preser, arr, cnt);
  } else {
    (void)sj_srv_rm3_preser_reset_tick(&g_srv_rm3_preser, NULL, 0u);
  }
}

typedef void (*srv_rm3_deref_fn)(void *rm3, void *replica, uint8_t world_id);
typedef void (*srv_rm3_dereflist_fn)(void *rm3, void *list_ptr, void *out_list, uint8_t world_id);
static srv_rm3_deref_fn     g_srv_orig_rm3_deref = NULL;
static srv_rm3_dereflist_fn g_srv_orig_rm3_dereflist = NULL;

static void sj_srv_rm3_deref_hook(void *rm3, void *replica, uint8_t world_id)
{
  if (!sj_srv_is_pure_client() && g_srv_rm3_preser.any_serialized && replica)
    sj_srv_rm3_preser_on_deref(&g_srv_rm3_preser, replica);
  g_srv_orig_rm3_deref(rm3, replica, world_id);
}

static void sj_srv_rm3_dereflist_hook(void *rm3, void *list_ptr, void *out_list, uint8_t world_id)
{
  if (!sj_srv_is_pure_client() && g_srv_rm3_preser.any_serialized && list_ptr) {
    void *const *arr = *(void *const *const *)list_ptr;
    uint32_t cnt     = *(const uint32_t *)((const uint8_t *)list_ptr + 0x08);
    if (arr && cnt > 0u) {
      if (cnt > 64u) {
        /* Large batch deref: trigger safe stock fallback on next Update tick! */
        g_srv_rm3_preser.overflow = 1u;
      } else {
        uint32_t i;
        for (i = 0u; i < cnt; i++)
          sj_srv_rm3_preser_on_deref(&g_srv_rm3_preser, arr[i]);
      }
    }
  }
  g_srv_orig_rm3_dereflist(rm3, list_ptr, out_list, world_id);
}

static int sj_srv_install_opt31_rm3_preser(int opt14_clean_ok)
{
  static const uint8_t sig_deref[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x41
  };
  static const uint8_t sig_dereflist[16] = {
    0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x54, 0x41, 0x55,
    0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xa0
  };
  static const uint8_t sig_preser_loop[45] = {
    0x45, 0x8b, 0xdd, 0x45, 0x39, 0x6e, 0x18, 0x76, 0x24,
    0x49, 0x8b, 0xd5, 0x0f, 0x1f, 0x40, 0x00, 0x49, 0x8b,
    0x46, 0x10, 0x41, 0xff, 0xc3, 0x48, 0x83, 0xc2, 0x08,
    0x48, 0x8b, 0x4c, 0x02, 0xf8, 0x44, 0x88, 0xa9, 0x78,
    0x01, 0x00, 0x00, 0x45, 0x3b, 0x5e, 0x18, 0x72, 0xe3
  };
  uintptr_t o_d = 0, o_dl = 0;
  uint8_t *stub;
  uint8_t *target;
  intptr_t rel;

  if (!opt14_clean_ok)
    return 0;
  if (!sj_srv_verify_bytes(g_srv_rvas->rm3.update_preser, sig_preser_loop,
                           sizeof(sig_preser_loop), "RM3::Update_PreSerLoop"))
    return 0;
  if (!sj_srv_install_detour(g_srv_rvas->rm3.dereference, sig_deref, sizeof(sig_deref), 10,
                             (uintptr_t)sj_srv_rm3_deref_hook, &o_d,
                             "RM3::Dereference"))
    return 0;
  g_srv_orig_rm3_deref = (srv_rm3_deref_fn)o_d;
  if (!sj_srv_install_detour(g_srv_rvas->rm3.dereference_list, sig_dereflist, sizeof(sig_dereflist), 12,
                             (uintptr_t)sj_srv_rm3_dereflist_hook, &o_dl,
                             "RM3::DereferenceList"))
    return 0;
  g_srv_orig_rm3_dereflist = (srv_rm3_dereflist_fn)o_dl;
  g_srv_opt31_deref_hooked = 1;

  stub = sj_srv_alloc_island_bytes(32);
  if (!stub)
    return 0;
  {
    uintptr_t fn_addr = (uintptr_t)sj_srv_rm3_preser_entry;
    /* mov rcx, r14; sub rsp, 0x28; mov rax, fn; call rax; add rsp, 0x28; ret */
    stub[0]  = 0x4c; stub[1]  = 0x89; stub[2]  = 0xf1;
    stub[3]  = 0x48; stub[4]  = 0x83; stub[5]  = 0xec; stub[6]  = 0x28;
    stub[7]  = 0x48; stub[8]  = 0xb8;
    memcpy(stub + 9, &fn_addr, sizeof(fn_addr));
    stub[17] = 0xff; stub[18] = 0xd0;
    stub[19] = 0x48; stub[20] = 0x83; stub[21] = 0xc4; stub[22] = 0x28;
    stub[23] = 0xc3;
    memset(stub + 24, 0x90, 8);
    FlushInstructionCache(GetCurrentProcess(), stub, 32);
  }
  target = (uint8_t *)(g_srv_base + g_srv_rvas->rm3.update_preser);
  rel = (intptr_t)stub - (intptr_t)(target + 5);
  if (rel < INT32_MIN || rel > INT32_MAX)
    return 0;
  uint8_t replacement[sizeof(sig_preser_loop)];
  memset(replacement,0x90,sizeof(replacement));
  int32_t relative=(int32_t)rel;
  replacement[0]=0xe8;
  memcpy(replacement+1,&relative,4);
  replacement[5]=0xeb;
  replacement[6]=0x26;
  if (!fl_stage(target,replacement,sizeof(replacement))) return 0;
  return 1;
}

static int sj_srv_rm3_sendser_hook(void *conn, void *lsr, void *sp, uint64_t cur_time,
                                   uint8_t force_send, void *world, uint64_t cur_tick)
{
  uint8_t *replica;
  ++fl_serializations;
  if (sj_srv_is_pure_client())
    return g_srv_orig_rm3_sendser(conn, lsr, sp, cur_time, force_send, world, cur_tick);
  replica = lsr ? *(uint8_t **)lsr : NULL;
  if (replica && replica[0x178] == 0u) {
    int is_nc = (*(void *const *)replica == (const void *)(g_srv_base + g_srv_rvas->rm3.vtbl_netcomp_rm3));
    if (is_nc) {
      uint64_t net_id = *(const uint64_t *)(replica + 0x08);
      int has_nid = (net_id != UINT64_MAX);
      int is_init = (*(void *const *)((const uint8_t *)lsr + 0x10) == NULL);
      const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
      int nm_cli = (!nm || nm[0x308] != 0u);
      const uint8_t *ent = *(const uint8_t *const *)(replica - 0x08);
      int ent_inv = (!ent || ent[0x20c] != 0u);
      uint32_t last_mode = *(const uint32_t *)(replica + 0x2e8);
      uint32_t bs_bits   = *(const uint32_t *)(replica + 0x1c8);
      int all_clean = 0;
      int dec;

      if (has_nid && !force_send && !is_init && !nm_cli && !ent_inv &&
          last_mode == 0u && bs_bits == 0u) {
        if (sj_srv_rm3_ent_header_is_clean(ent[0x198], ent[0x1c1],
                                           *(const uint64_t *)(ent + 0x1b8))) {
          uint8_t *const *cb = *(uint8_t *const *const *)(ent + 0x100);
          uint8_t *const *ce = *(uint8_t *const *const *)(ent + 0x108);
          all_clean = 1;
          for (; cb < ce; cb++) {
            if (!sj_srv_rm3_comp_is_clean(*cb, g_srv_base)) {
              all_clean = 0;
              break;
            }
          }
        }
      }

      dec = sj_srv_rm3_send_serialize_decide(is_nc, has_nid, force_send != 0,
                                             is_init, nm_cli, ent_inv,
                                             last_mode, bs_bits, all_clean);
      if (dec == 1)
        return 1;
      if (dec == 2) {
        *(uint32_t *)(replica + 0x2e8) = 2u;
        return 1;
      }
    }
  }
  {
    uint8_t was_set = replica ? replica[0x178] : 1u;
    int rc = g_srv_orig_rm3_sendser(conn, lsr, sp, cur_time, force_send, world, cur_tick);
    if (replica && !was_set && replica[0x178] != 0u)
      sj_srv_rm3_preser_mark_dirty(&g_srv_rm3_preser, replica);
    return rc;
  }
}

static int sj_srv_install_opt14_rm3(int want_v3, int want_full,
                                    int *out_clean, int *out_ser, int *out_post,
                                    int *out_tags, int *out_bsw)
{
  static const uint8_t sig_ss[16] = {
    0x40, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56,
    0x48, 0x83, 0xec, 0x60, 0x48, 0x8b, 0x32, 0x4c
  };
  static const uint8_t sig_ser[16] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4c,
    0x24, 0x08, 0x56, 0x57, 0x48, 0x81, 0xec, 0xa8
  };
  static const uint8_t sig_post[16] = {
    0x40, 0x55, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0x05, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xe9
  };
  static const uint8_t mask_post[16] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff
  };
  static const uint8_t sig_ent_ser[8]  = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x6c};
  static const uint8_t sig_ent_post[8] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x40, 0x80, 0xb9};
  static const uint8_t sig_bs_wb[8]    = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c};
  static const uint8_t sig_bs_rst[8]   = {0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x08, 0xc3};
  static const uint8_t sig_gn_null[3]  = {0x33, 0xc0, 0xc3};
  static const uint8_t sig_u32_f[3]    = {0x32, 0xc0, 0xc3};
  static const uint8_t sig_u32_t[3]    = {0xb0, 0x01, 0xc3};
  static const uint8_t sig_ser_tags[16] = {
    0x40, 0x57, 0x41, 0x54, 0x41, 0x55, 0x48, 0x81,
    0xec, 0xb0, 0x01, 0x00, 0x00, 0x48, 0x8b, 0x05
  };
  static const uint8_t sig_bs_reall[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83};
  static const uint8_t sig_bs_wbs[8]   = {0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x02, 0x8b};
  uintptr_t bsw_rvas[4] = {
    g_srv_rvas->rm3.ssic_bsw_1, g_srv_rvas->rm3.ssic_bsw_2,
    g_srv_rvas->rm3.ssic_bsw_3, g_srv_rvas->rm3.ssic_bsw_4
  };
  uint8_t sig_bsw[4][5];
#if FL_GAME_BUILD == 765779
  uintptr_t nc_getnetid_rva = g_srv_rvas->is_client ? 0x2d1c80UL : 0x27c5e0UL;
  uintptr_t nc_queryser_rva = g_srv_rvas->is_client ? 0x0a85f0UL : 0x09d040UL;
#elif FL_GAME_BUILD == 768513
  uintptr_t nc_getnetid_rva = g_srv_rvas->is_client ? 0x397fb0UL : 0x27fd00UL;
  uintptr_t nc_queryser_rva = g_srv_rvas->is_client ? 0x0abb90UL : 0x09ea70UL;
#else
  uintptr_t nc_getnetid_rva = g_srv_rvas->is_client ? 0x2f49e0UL : 0x27fd00UL;
  uintptr_t nc_queryser_rva = g_srv_rvas->is_client ? 0xabb80UL : 0x09ea70UL;
#endif
  uintptr_t orig = 0;
  int ok_c = 0, ok_s = 0, ok_p = 0, ok_t = 0, ok_b = 0;
  int bi;

  for (bi = 0; bi < 4; bi++) {
    int32_t rel = (int32_t)((intptr_t)g_srv_rvas->rm3.bs_write_bs -
                            (intptr_t)(bsw_rvas[bi] + 5));
    sig_bsw[bi][0] = 0xe8;
    memcpy(&sig_bsw[bi][1], &rel, 4);
  }

  g_srv_rm3_full_enabled = (want_v3 && want_full) ? 1 : 0;

  if (!sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 3, nc_getnetid_rva, "NetComp::GetNetID") ||
      !sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 0x98 / 8, nc_queryser_rva, "NetComp::QuerySer") ||
      !sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 0xa0 / 8, g_srv_rvas->rm3.netcomp_postser, "NetComp::PostSer") ||
      !sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 0xa8 / 8, g_srv_rvas->rm3.netcomp_serialize, "NetComp::Serialize")) {
    *out_clean = 0; *out_ser = 0; *out_post = 0; *out_tags = 0; *out_bsw = 0;
    return 0;
  }
  if (sj_srv_install_detour(g_srv_rvas->rm3.send_ser_if_chg, sig_ss, sizeof(sig_ss), 12,
                            (uintptr_t)sj_srv_rm3_sendser_hook, &orig,
                            "Connection_RM3::SendSerializeIfChanged")) {
    g_srv_orig_rm3_sendser = (srv_rm3_sendser_fn)orig;
    ok_c = 1;
  }
  if (want_v3 &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.comp_getnet_null, sig_gn_null, 3, "cComp::GetNet_Null") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.comp_uses32_false, sig_u32_f, 3, "cComp::Uses32_False") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.comp_uses32_true, sig_u32_t, 3, "cComp::Uses32_True") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.ent_serialize_fn, sig_ent_ser, 8, "cEntity::Serialize") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.ent_postser_fn, sig_ent_post, 8, "cEntity::PostSerialize") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.bs_write_bits, sig_bs_wb, 8, "BitStream::WriteBits") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.bs_reset, sig_bs_rst, 8, "BitStream::Reset")) {
    orig = 0;
    if (sj_srv_install_detour(g_srv_rvas->rm3.netcomp_serialize, sig_ser, sizeof(sig_ser), 10,
                              (uintptr_t)sj_srv_netcomp_serialize_hook, &orig,
                              "cNetworkComponent::Serialize")) {
      g_srv_orig_nc_serialize = (srv_netcomp_ser_fn)orig;
      ok_s = 1;
    }
    orig = 0;
    {
      int32_t nm_disp = 0;
      uintptr_t nm_tgt;
      memcpy(&nm_disp, (const uint8_t *)(g_srv_base + g_srv_rvas->rm3.netcomp_postser) + 9, 4);
      nm_tgt = (uintptr_t)((intptr_t)(g_srv_rvas->rm3.netcomp_postser + 13) + (intptr_t)nm_disp);
      if (nm_tgt == g_srv_rvas->g_netmgr &&
          sj_srv_install_detour_masked(g_srv_rvas->rm3.netcomp_postser, sig_post, mask_post,
                                       sizeof(sig_post), 6,
                                       (uintptr_t)sj_srv_netcomp_postser_hook, &orig,
                                       "cNetworkComponent::PostSerialize")) {
        g_srv_orig_nc_postser = (srv_netcomp_postser_fn)orig;
        ok_p = 1;
      } else if (nm_tgt != g_srv_rvas->g_netmgr && g_srv_log) {
        g_srv_log("SrvOpt skip cNetworkComponent::PostSerialize: g_netmgr disp mismatch (got 0x%llx exp 0x%llx)",
                  (unsigned long long)nm_tgt, (unsigned long long)g_srv_rvas->g_netmgr);
      }
    }
  }
  /* Opt 14 v4: Zero-alloc cEntity::SerializeTags + 4x fast BitStream::Write(BitStream*). */
  if (want_full) {
    orig = 0;
    if (sj_srv_verify_bytes(g_srv_rvas->rm3.bs_add_bits_realloc, sig_bs_reall, 8, "BitStream::AddBitsRealloc") &&
        sj_srv_install_detour(g_srv_rvas->rm3.ent_serialize_tags, sig_ser_tags, sizeof(sig_ser_tags), 13,
                              (uintptr_t)sj_srv_ent_serialize_tags_hook, &orig,
                              "cEntity::SerializeTags")) {
      g_srv_orig_ent_ser_tags = (srv_ent_ser_tags_fn)orig;
      ok_t = 1;
    }
    if (sj_srv_verify_bytes(g_srv_rvas->rm3.bs_write_bs, sig_bs_wbs, 8, "BitStream::WriteBS") &&
        sj_srv_verify_bytes(bsw_rvas[0], sig_bsw[0], 5, "SSIC::BSWrite1") &&
        sj_srv_verify_bytes(bsw_rvas[1], sig_bsw[1], 5, "SSIC::BSWrite2") &&
        sj_srv_verify_bytes(bsw_rvas[2], sig_bsw[2], 5, "SSIC::BSWrite3") &&
        sj_srv_verify_bytes(bsw_rvas[3], sig_bsw[3], 5, "SSIC::BSWrite4")) {
      uint8_t *stub = sj_srv_alloc_island_bytes(16);
      if (stub) {
        uintptr_t target = (uintptr_t)sj_srv_bs_write_bs_fast;
        stub[0] = 0xff; stub[1] = 0x25;
        stub[2] = 0x00; stub[3] = 0x00; stub[4] = 0x00; stub[5] = 0x00;
        memcpy(stub + 6, &target, sizeof(target));
        stub[14] = 0x90; stub[15] = 0x90;
        FlushInstructionCache(GetCurrentProcess(), stub, 16);
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[0], sig_bsw[0], stub, "SSIC::BSWrite1")) ok_b++;
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[1], sig_bsw[1], stub, "SSIC::BSWrite2")) ok_b++;
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[2], sig_bsw[2], stub, "SSIC::BSWrite3")) ok_b++;
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[3], sig_bsw[3], stub, "SSIC::BSWrite4")) ok_b++;
      }
    }
  }
  *out_clean = ok_c;
  *out_ser   = ok_s;
  *out_post  = ok_p;
  *out_tags  = ok_t;
  *out_bsw   = ok_b;
  return (ok_c || ok_s || ok_p || ok_t || ok_b);
}

/* =========================================================================
** Opt 15: cEntityManager::Update & WallUpdate O(1) Noop Pool Skip
** ========================================================================= */

static void sj_srv_em_update_fast(void *em_ptr, float dt)
{
  typedef void (*batch_fn_t)(float);
  typedef void (*comp_upd_fn_t)(void *, float);
  typedef void (*flush_fn_t)(void *);
  uint8_t *em = (uint8_t *)em_ptr;
  const uint8_t *sim = *(const uint8_t *const *)(em + 0x10);
  const uint8_t *st = sim ? *(const uint8_t *const *)(sim + 0xb8) : NULL;
  uint32_t mode = st ? *(const uint32_t *)(st + 0x20) : 0u;
  void *noop_fn = (void *)(g_srv_base + g_srv_rvas->core.comp_postupdate_noop);

  if (mode != 1u && mode != 2u) {
    uint8_t **lb = *(uint8_t ***)(em + 0x40);
    uint8_t **le = *(uint8_t ***)(em + 0x48);
    em[0x268] = 0;
    for (; lb < le; lb++) {
      uint8_t *list = *lb;
      if (list[0x50] != 0u) {
        batch_fn_t bfn = *(batch_fn_t *)(list + 0x48);
        if (bfn) {
          bfn(dt);
        } else {
          void **cb = *(void ***)(list + 0x30);
          void **ce = *(void ***)(list + 0x38);
          if (cb < ce) {
            void *fn = (*(void *const *const *)(*cb))[1]; /* +0x08 */
            if (fn != noop_fn) {
              for (; cb < ce; cb++) {
                void *c = *cb;
                ((comp_upd_fn_t)((*(void *const *const *)c)[1]))(c, dt);
              }
            }
          }
        }
      } else {
        void **cb = *(void ***)(list + 0x10);
        void **ce = *(void ***)(list + 0x18);
        if (cb < ce) {
          void *fn = (*(void *const *const *)(*cb))[1];
          if (fn != noop_fn) {
            for (; cb < ce; cb++) {
              void *c = *cb;
              ((comp_upd_fn_t)((*(void *const *const *)c)[1]))(c, dt);
            }
          }
        }
      }
    }
    em[0x268] = 1;
  }
  ((flush_fn_t)(g_srv_base + g_srv_rvas->core.em_flush_pending))(em);
}

static void sj_srv_em_wallupdate_fast(void *em_ptr, float dt)
{
  typedef void (*comp_wupd_fn_t)(void *, float);
  uint8_t *em = (uint8_t *)em_ptr;
  const uint8_t *sim = *(const uint8_t *const *)(em + 0x10);
  const uint8_t *st = sim ? *(const uint8_t *const *)(sim + 0xb8) : NULL;
  uint32_t mode = st ? *(const uint32_t *)(st + 0x20) : 0u;
  void *noop_fn = (void *)(g_srv_base + g_srv_rvas->core.comp_postupdate_noop);

  if (mode != 1u && mode != 2u) {
    uint8_t **lb = *(uint8_t ***)(em + 0x60);
    uint8_t **le = *(uint8_t ***)(em + 0x68);
    for (; lb < le; lb++) {
      uint8_t *list = *lb;
      void **cb = list[0x50] ? *(void ***)(list + 0x30) : *(void ***)(list + 0x10);
      void **ce = list[0x50] ? *(void ***)(list + 0x38) : *(void ***)(list + 0x18);
      if (cb < ce) {
        void *fn = (*(void *const *const *)(*cb))[2]; /* +0x10 */
        if (fn != noop_fn) {
          for (; cb < ce; cb++) {
            void *c = *cb;
            ((comp_wupd_fn_t)((*(void *const *const *)c)[2]))(c, dt);
          }
        }
      }
    }
  } else {
    uint8_t **lb = *(uint8_t ***)(em + 0xc0);
    uint8_t **le = *(uint8_t ***)(em + 0xc8);
    em[0x268] = 0;
    for (; lb < le; lb++) {
      uint8_t *list = *lb;
      void **cb = list[0x50] ? *(void ***)(list + 0x30) : *(void ***)(list + 0x10);
      void **ce = list[0x50] ? *(void ***)(list + 0x38) : *(void ***)(list + 0x18);
      if (cb < ce) {
        void *fn = (*(void *const *const *)(*cb))[5]; /* +0x28 */
        if (fn != noop_fn) {
          for (; cb < ce; cb++) {
            void *c = *cb;
            ((comp_wupd_fn_t)((*(void *const *const *)c)[5]))(c, dt);
          }
        }
      }
    }
    em[0x268] = 1;
  }
}

static int sj_srv_install_opt15_em_updates(int *out_upd, int *out_wupd)
{
  static const uint8_t sig_upd[16] = {
    0x40, 0x55, 0x48, 0x83, 0xec, 0x50, 0x48, 0x8b,
    0xe9, 0x4c, 0x8d, 0x05, 0x00, 0x00, 0x00, 0x00
  };
  static const uint8_t mask_upd[16] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00
  };
  static const uint8_t sig_wupd[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
  };
  static const uint8_t sig_flush[8] = {
    0x40, 0x56, 0x48, 0x83, 0xec, 0x50, 0x48, 0x8b
  };
  int ok_u = 0, ok_w = 0;

  if (sj_srv_verify_bytes(g_srv_rvas->core.em_flush_pending, sig_flush, 8, "cEM::FlushPending") &&
      sj_srv_install_detour_masked(g_srv_rvas->core.em_update, sig_upd, mask_upd,
                                   sizeof(sig_upd), 9,
                                   (uintptr_t)sj_srv_em_update_fast, NULL,
                                   "cEntityManager::Update")) {
    ok_u = 1;
  }
  if (sj_srv_install_detour(g_srv_rvas->core.em_wallupdate, sig_wupd, sizeof(sig_wupd), 10,
                            (uintptr_t)sj_srv_em_wallupdate_fast, NULL,
                            "cEntityManager::WallUpdate")) {
    ok_w = 1;
  }
  *out_upd = ok_u;
  *out_wupd = ok_w;
  return (ok_u || ok_w);
}

/* =========================================================================
** Opt 16: Fast Scalar & net_string Lua set/set_local (nv-lua-set-fast)
** ========================================================================= */

static int sj_srv_nv_set_dispatch(void *nv_ptr, lua_State *L, int is_local)
{
  FL_ROUTE(5,nv_ptr,L,is_local);
  typedef int (*nv_vfn_t)(void *, lua_State *);
  if (!fl_vm_ok(L)) return ((nv_vfn_t)((*(void *const *const *)nv_ptr)[is_local ? 6 : 7]))(nv_ptr,L);
  uint8_t *nv = (uint8_t *)nv_ptr;
  uintptr_t vtbl_addr = *(const uintptr_t *)nv;
  uintptr_t v_rva = (vtbl_addr >= g_srv_base) ? (vtbl_addr - g_srv_base) : 0;

  if (L->top > L->base) {
    const TValue *tv = L->base;
    if (L->top!=L->base+1 || (tvisnum(tv) &&
         (!isfinite(numV(tv)) || numV(tv)<-2147483648. || numV(tv)>4294967295.)) ||
        (tvisstr(tv) && memchr(strVdata(tv),0,strV(tv)->len)))
      return ((nv_vfn_t)((*(void *const *const *)nv)[is_local?6:7]))(nv,L);
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_FLOAT].vtbl_rva && tvisnum(tv)) {
      if (sj_srv_nv_apply_f32(nv, (float)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if ((v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_BYTE].vtbl_rva || v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_TINYBYTE].vtbl_rva ||
         v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_SMALLBYTE].vtbl_rva) && tvisnum(tv)) {
      if (sj_srv_nv_apply_u8(nv, (uint8_t)(int64_t)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if ((v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_SHORTINT].vtbl_rva || v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_USHORTINT].vtbl_rva) &&
        tvisnum(tv)) {
      if (sj_srv_nv_apply_u16(nv, (uint16_t)(int64_t)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if ((v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_INT].vtbl_rva || v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_UINT].vtbl_rva) &&
        tvisnum(tv)) {
      if (sj_srv_nv_apply_u32(nv, (uint32_t)(int64_t)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_BOOL].vtbl_rva && tvisbool(tv)) {
      if (sj_srv_nv_apply_u8(nv, tvistrue(tv) ? 1 : 0, is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_HASH].vtbl_rva && (tvisstr(tv) || tvisnum(tv))) {
      uint32_t h;
      if (tvisstr(tv)) {
        const GCstr *s = strV(tv);
        h = sj_srv_string_hash_len(strdata(s), s->len);
      } else {
        h = (uint32_t)(int64_t)numV(tv);
      }
      if (is_local) {
        uint8_t fl = nv[0x08];
        *(uint32_t *)(nv + 0x40) = h;
        *(void **)(nv + 0x48) = NULL;
        if (fl != 0x0bu)
          nv[0x08] = (uint8_t)(fl | 0x0cu);
      } else if (*(uint32_t *)(nv + 0x40) != h) {
        *(uint32_t *)(nv + 0x40) = h;
        *(void **)(nv + 0x48) = NULL;
        sj_srv_nv_mark_dirty(nv);
      } else if (nv[0x08] & 0x04u) {
        sj_srv_nv_mark_dirty(nv);
      }
      return 0;
    }
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_STRING].vtbl_rva && !is_local && tvisstr(tv)) {
      /* Unchanged net_string fast-skip (zero temporary RakString alloc!) */
      const uint8_t *ss = *(const uint8_t *const *)(nv + 0x40);
      if (ss && (nv[0x08] & 0x04u) == 0u) {
        const char *cur = *(const char *const *)(ss + 0x20);
        const GCstr *s = strV(tv);
        if (cur && strcmp(cur, strdata(s)) == 0)
          return 0;
      }
    }
  }
  /* Fallback to concrete vtable slot (+0x30 set_local, +0x38 set) */
  return ((nv_vfn_t)((*(void *const *const *)nv)[is_local ? 6 : 7]))(nv, L);
}

static int sj_srv_nv_set_local_hook(void *nv, lua_State *L)
{
  return sj_srv_nv_set_dispatch(nv, L, 1);
}

static int sj_srv_nv_set_hook(void *nv, lua_State *L)
{
  return sj_srv_nv_set_dispatch(nv, L, 0);
}

static int sj_srv_install_opt16_nv_fast(void)
{
  static const uint8_t sig_sl[8] = {0x48, 0x8b, 0x01, 0xff, 0x60, 0x30, 0xcc, 0xcc};
  static const uint8_t sig_st[8] = {0x48, 0x8b, 0x01, 0xff, 0x60, 0x38, 0xcc, 0xcc};
  static const uint8_t sig_md[7] = {0xc6, 0x41, 0x08, 0x0b, 0x48, 0x8b, 0x15};
  int ok = 0;

  if (!sj_srv_verify_bytes(g_srv_rvas->nv.mark_dirty, sig_md, sizeof(sig_md), "cNetVar::MarkDirty"))
    return 0;
  if (sj_srv_install_detour(g_srv_rvas->nv.set_local_thunk, sig_sl, sizeof(sig_sl), 6,
                            (uintptr_t)sj_srv_nv_set_local_hook, NULL,
                            "cNetVar::set_local"))
    ok++;
  if (sj_srv_install_detour(g_srv_rvas->nv.set_thunk, sig_st, sizeof(sig_st), 6,
                            (uintptr_t)sj_srv_nv_set_hook, NULL,
                            "cNetVar::set"))
    ok++;
  return (ok == 2);
}

/* =========================================================================
** Opt 17: Bullet Step Pipeline Fast (bullet-step-fast: applyDamping,
**         predictIntegratedTransform, createPredictiveContacts, sortIslands)
** ========================================================================= */

/* Opt 17-1: Bit-exact 8-slot direct-mapped cache for powf(1.0f - damp, dt) */
SJ_SRV_API float sj_srv_bt_damping_factor_cached(SjSrvBtDampCache *c,
                                                 float damp, float dt)
{
  uint32_t db = 0u, tb = 0u, idx;
  float factor;
  if (damp == 0.0f && isfinite(dt))
    return 1.0f;
  memcpy(&db, &damp, sizeof(db));
  memcpy(&tb, &dt, sizeof(tb));
  if (c) {
    idx = (db ^ (tb * 2654435761u)) & (SJ_SRV_BT_DAMP_CACHE_SIZE - 1u);
    if (c->slots[idx].valid &&
        c->slots[idx].damp_bits == db &&
        c->slots[idx].dt_bits == tb) {
      return c->slots[idx].factor;
    }
    factor = powf(1.0f - damp, dt);
    c->slots[idx].damp_bits = db;
    c->slots[idx].dt_bits = tb;
    c->slots[idx].factor = factor;
    c->slots[idx].valid = 1u;
    return factor;
  }
  return powf(1.0f - damp, dt);
}

/* Opt 17-2: Zero-angular-velocity fast path for btRigidBody::predictIntegratedTransform
   (MSVC x64 layout verified @ 0x374670: worldTransform @ +0x10..+0x48,
    linearVelocity @ +0x160..+0x168, angularVelocity @ +0x170..+0x178). */
SJ_SRV_API int sj_srv_bt_predict_integrated_zero_angvel(const uint8_t *body,
                                                        float dt, uint8_t *out_tr)
{
  uint32_t ax, ay, az;
  float b00, b01, b02, b10, b11, b12, b20, b21, b22;
  float ox, oy, oz, vx, vy, vz;
  if (!body || !out_tr)
    return 0;
  memcpy(&ax, body + 0x170, 4u);
  memcpy(&ay, body + 0x174, 4u);
  memcpy(&az, body + 0x178, 4u);
  if (((ax | ay | az) & 0x7fffffffu) != 0u)
    return 0;
  /* Copy 3x3 basis rows first (safe even if out_tr aliases body+0x10). */
  memcpy(&b00, body + 0x10, 4u); memcpy(&b01, body + 0x14, 4u); memcpy(&b02, body + 0x18, 4u);
  memcpy(&b10, body + 0x20, 4u); memcpy(&b11, body + 0x24, 4u); memcpy(&b12, body + 0x28, 4u);
  memcpy(&b20, body + 0x30, 4u); memcpy(&b21, body + 0x34, 4u); memcpy(&b22, body + 0x38, 4u);
  memcpy(&ox,  body + 0x40, 4u); memcpy(&oy,  body + 0x44, 4u); memcpy(&oz,  body + 0x48, 4u);
  memcpy(&vx,  body + 0x160, 4u); memcpy(&vy, body + 0x164, 4u); memcpy(&vz, body + 0x168, 4u);
  *(float *)(out_tr + 0x00) = b00; *(float *)(out_tr + 0x04) = b01;
  *(float *)(out_tr + 0x08) = b02; *(uint32_t *)(out_tr + 0x0c) = 0u;
  *(float *)(out_tr + 0x10) = b10; *(float *)(out_tr + 0x14) = b11;
  *(float *)(out_tr + 0x18) = b12; *(uint32_t *)(out_tr + 0x1c) = 0u;
  *(float *)(out_tr + 0x20) = b20; *(float *)(out_tr + 0x24) = b21;
  *(float *)(out_tr + 0x28) = b22; *(uint32_t *)(out_tr + 0x2c) = 0u;
  *(float *)(out_tr + 0x30) = ox + vx * dt;
  *(float *)(out_tr + 0x34) = oy + vy * dt;
  *(float *)(out_tr + 0x38) = oz + vz * dt;
  *(uint32_t *)(out_tr + 0x3c) = 0u;
  return 1;
}

/* Opt 17-4: O(N) path-compression + already-sorted check + counting sort
   replacing O(N log N) quicksort in btUnionFind::sortIslands (0x3c1b00). */
SJ_SRV_API int sj_srv_bt_uf_sort_islands_kernel(SjSrvBtUfElem *elems, int n,
                                                int32_t *counts,
                                                SjSrvBtUfElem *tmp)
{
  int i, sorted = 1, prev = 0;
  int32_t acc;
  if (!elems || n <= 0)
    return 1;
  for (i = 0; i < n; i++) {
    int32_t x = i;
    int32_t p = elems[x].m_id;
    if (p < 0 || p >= n)
      return 0;
    while (p != x) {
      int32_t gp = elems[p].m_id;
      if (gp < 0 || gp >= n)
        return 0;
      elems[x].m_id = gp;
      x = gp;
      p = elems[x].m_id;
      if (p < 0 || p >= n)
        return 0;
    }
    elems[i].m_id = x;
    if (i > 0 && x < prev)
      sorted = 0;
    prev = x;
  }
  if (sorted || n <= 1)
    return 1;
  if (!counts || !tmp)
    return 0;
  memset(counts, 0, (size_t)n * sizeof(int32_t));
  for (i = 0; i < n; i++)
    counts[elems[i].m_id]++;
  acc = 0;
  for (i = 0; i < n; i++) {
    int32_t c = counts[i];
    counts[i] = acc;
    acc += c;
  }
  for (i = 0; i < n; i++) {
    int32_t dst = counts[elems[i].m_id]++;
    tmp[dst] = elems[i];
  }
  memcpy(elems, tmp, (size_t)n * sizeof(SjSrvBtUfElem));
  return 1;
}

typedef void (*srv_bt_apply_damp_fn)(void *body, float dt);
typedef void (*srv_bt_pred_integ_fn)(const void *body, float dt, void *out_tr);
typedef void (*srv_bt_create_pred_fn)(void *world, float dt);
typedef void (*srv_bt_uf_sort_fn)(void *uf);

static srv_bt_apply_damp_fn  g_srv_orig_bt_apply_damp  = NULL;
static srv_bt_pred_integ_fn  g_srv_orig_bt_pred_integ  = NULL;
static srv_bt_create_pred_fn g_srv_orig_bt_create_pred = NULL;
static srv_bt_uf_sort_fn     g_srv_orig_bt_uf_sort     = NULL;
static SjSrvBtDampCache      g_srv_bt_damp_cache;
static int32_t              *g_srv_bt_uf_counts        = NULL;
static SjSrvBtUfElem        *g_srv_bt_uf_tmp           = NULL;
static int                   g_srv_bt_uf_cap           = 0;

static void sj_srv_bt_apply_damping_hook(void *body_ptr, float dt)
{
  uint8_t *body = (uint8_t *)body_ptr;
  float lin_d, ang_d;
  /* Exact MSVC btRigidBody offsets verified @ 0x373500 */
  if (!body || body[0x1f8] != 0u) {
    g_srv_orig_bt_apply_damp(body_ptr, dt);
    return;
  }
  lin_d = *(const float *)(body + 0x1f0);
  ang_d = *(const float *)(body + 0x1f4);
  if (lin_d != 0.0f) {
    float f = sj_srv_bt_damping_factor_cached(&g_srv_bt_damp_cache, lin_d, dt);
    *(float *)(body + 0x160) *= f;
    *(float *)(body + 0x164) *= f;
    *(float *)(body + 0x168) *= f;
  }
  if (ang_d != 0.0f) {
    float f = sj_srv_bt_damping_factor_cached(&g_srv_bt_damp_cache, ang_d, dt);
    *(float *)(body + 0x170) *= f;
    *(float *)(body + 0x174) *= f;
    *(float *)(body + 0x178) *= f;
  }
}

static void sj_srv_bt_pred_integ_hook(const void *body_ptr, float dt, void *out_tr)
{
  if (sj_srv_bt_predict_integrated_zero_angvel((const uint8_t *)body_ptr, dt, (uint8_t *)out_tr))
    return;
  g_srv_orig_bt_pred_integ(body_ptr, dt, out_tr);
}

static void sj_srv_bt_create_pred_contacts_hook(void *world_ptr, float dt)
{
  uint8_t *world = (uint8_t *)world_ptr;
  int32_t n, i;
  uint8_t **bodies;
  uint8_t use_ccd;

  /* Exact MSVC offsets verified @ 0x37a930..0x37aae5 */
  if (!world ||
      *(const int32_t *)(world + 0x1ac) > 0 ||
      *(void *const *)(world + 0x1b8) != NULL) {
    g_srv_orig_bt_create_pred(world_ptr, dt);
    return;
  }

  world[0x1c0] = 1u;
  *(void **)(world + 0x1b8) = NULL;
  *(uint32_t *)(world + 0x1ac) = 0u;
  *(uint32_t *)(world + 0x1b0) = 0u;

  n = *(const int32_t *)(world + 0x144);
  if (n <= 0)
    return;
  bodies = *(uint8_t ***)(world + 0x150);
  use_ccd = world[0x40];
  for (i = 0; i < n; i++) {
    uint8_t *body = bodies[i];
    *(float *)(body + 0x118) = 1.0f;
    if (use_ccd) {
      int32_t act = *(const int32_t *)(body + 0xf4);
      if (act != 5 && act != 2 && (body[0xe8] & 3u) == 0u) {
        float ccd = *(const float *)(body + 0x120);
        if (!(ccd * ccd == 0.0f)) {
          g_srv_orig_bt_create_pred(world_ptr, dt);
          return;
        }
      }
    }
  }
}

static void sj_srv_bt_uf_sort_islands_hook(void *uf_ptr)
{
  uint8_t *uf = (uint8_t *)uf_ptr;
  int n;
  SjSrvBtUfElem *elems;

  if (!uf) {
    g_srv_orig_bt_uf_sort(uf_ptr);
    return;
  }
  n = *(const int32_t *)(uf + 0x04);
  if (n <= 0)
    return;
  elems = *(SjSrvBtUfElem **)(uf + 0x10);
  if (!elems)
    return;
  if (n > g_srv_bt_uf_cap) {
    int new_cap = (n < 2048) ? 2048 : (n + (n >> 1));
    int32_t *nc = (int32_t *)realloc(g_srv_bt_uf_counts, (size_t)new_cap * sizeof(int32_t));
    SjSrvBtUfElem *nt = (SjSrvBtUfElem *)realloc(g_srv_bt_uf_tmp, (size_t)new_cap * sizeof(SjSrvBtUfElem));
    if (nc) g_srv_bt_uf_counts = nc;
    if (nt) g_srv_bt_uf_tmp = nt;
    if (nc && nt) {
      g_srv_bt_uf_cap = new_cap;
    } else {
      g_srv_orig_bt_uf_sort(uf_ptr);
      return;
    }
  }
  if (!sj_srv_bt_uf_sort_islands_kernel(elems, n, g_srv_bt_uf_counts, g_srv_bt_uf_tmp))
    g_srv_orig_bt_uf_sort(uf_ptr);
}

static int sj_srv_install_opt17_bt_step_fast(void)
{
  static const uint8_t sig_damp[16] = {
    0x40, 0x53, 0x48, 0x81, 0xec, 0x80, 0x00, 0x00,
    0x00, 0x0f, 0x29, 0x74, 0x24, 0x70, 0x44, 0x0f
  };
  static const uint8_t sig_pred_i[16] = {
    0x48, 0x83, 0xec, 0x38, 0x49, 0x8b, 0xc0, 0x48,
    0x8d, 0x91, 0x60, 0x01, 0x00, 0x00, 0x4c, 0x8d
  };
  static const uint8_t sig_pred_c[16] = {
    0x40, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x57,
    0x48, 0x81, 0xec, 0x30, 0x03, 0x00, 0x00, 0x45
  };
  static const uint8_t sig_uf[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x63,
    0x59, 0x04, 0x45, 0x33, 0xc0, 0x4c, 0x8b, 0xd1
  };
  uintptr_t orig = 0;
  int n = 0;

  memset(&g_srv_bt_damp_cache, 0, sizeof(g_srv_bt_damp_cache));
  if (sj_srv_install_detour(g_srv_rvas->bullet.apply_damping, sig_damp, sizeof(sig_damp), 9,
                            (uintptr_t)sj_srv_bt_apply_damping_hook, &orig,
                            "btRigidBody::applyDamping")) {
    g_srv_orig_bt_apply_damp = (srv_bt_apply_damp_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.predict_integrated, sig_pred_i, sizeof(sig_pred_i), 7,
                            (uintptr_t)sj_srv_bt_pred_integ_hook, &orig,
                            "btRigidBody::predictIntegratedTransform")) {
    g_srv_orig_bt_pred_integ = (srv_bt_pred_integ_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.create_pred_cont, sig_pred_c, sizeof(sig_pred_c), 8,
                            (uintptr_t)sj_srv_bt_create_pred_contacts_hook, &orig,
                            "btDiscreteDynamicsWorld::createPredictiveContacts")) {
    g_srv_orig_bt_create_pred = (srv_bt_create_pred_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.uf_sort_islands, sig_uf, sizeof(sig_uf), 6,
                            (uintptr_t)sj_srv_bt_uf_sort_islands_hook, &orig,
                            "btUnionFind::sortIslands")) {
    g_srv_orig_bt_uf_sort = (srv_bt_uf_sort_fn)orig;
    n++;
  }
  return n;
}

/* =========================================================================
** Opt 18: Bullet Integration & Activation Fast (bt-integ-fast, MSVC x64)
**   - Fused btDiscreteDynamicsWorld::integrateTransforms (0x376740)
**   - btRigidBody::updateInertiaTensor identity-basis fast path (0x374720)
**   - Fused btDiscreteDynamicsWorld::updateActivationState (0x376500)
** ========================================================================= */

SJ_SRV_API int sj_srv_bt_integrate_body_zero_angvel(uint8_t *body, float dt,
                                                    int use_ccd)
{
  uint32_t wx, wy, wz;
  float nx, ny, nz;

  /* Require non-static/non-kinematic (m_collisionFlags +0xe8). */
  if ((*(const uint32_t *)(body + 0xe8) & 3u) != 0u)
    return 0;

  /* Require CCD inactive on this body (m_ccdMotionThreshold +0x120). */
  if (use_ccd) {
    float ccd = *(const float *)(body + 0x120);
    if ((ccd * ccd) != 0.0f)
      return 0;
  }

  /* Check m_angularVelocity (+0x170..+0x178) == (0, 0, 0) (both +0.0f and -0.0f). */
  memcpy(&wx, body + 0x170, 4);
  memcpy(&wy, body + 0x174, 4);
  memcpy(&wz, body + 0x178, 4);
  if (((wx | wy | wz) & 0x7fffffffu) != 0u)
    return 0;

  /* Predicted origin: m_worldTransform.origin (+0x40) + m_linearVelocity (+0x160) * dt. */
  nx = *(const float *)(body + 0x40) + *(const float *)(body + 0x160) * dt;
  ny = *(const float *)(body + 0x44) + *(const float *)(body + 0x164) * dt;
  nz = *(const float *)(body + 0x48) + *(const float *)(body + 0x168) * dt;

  /* Inlined proceedToTransform (0x375390 -> 0x374da0 for non-kinematic):
     1. m_interpolationWorldTransform (+0x50..+0x8f) = newTransform
     2. m_interpolationLinearVelocity (+0x90) = m_linearVelocity (+0x160)
     3. m_interpolationAngularVelocity (+0xa0) = m_angularVelocity (+0x170)
     4. m_worldTransform.origin (+0x40..+0x4f) = newOrigin (basis unchanged -> skip updateInertiaTensor!) */
  memcpy(body + 0x50, body + 0x10, 48u);
  *(float *)(body + 0x80) = nx;
  *(float *)(body + 0x84) = ny;
  *(float *)(body + 0x88) = nz;
  *(uint32_t *)(body + 0x8c) = 0u;
  memcpy(body + 0x90, body + 0x160, 16u);
  memcpy(body + 0xa0, body + 0x170, 16u);
  *(float *)(body + 0x40) = nx;
  *(float *)(body + 0x44) = ny;
  *(float *)(body + 0x48) = nz;
  *(uint32_t *)(body + 0x4c) = 0u;
  return 1;
}

SJ_SRV_API int sj_srv_bt_update_inertia_tensor_fast(uint8_t *body)
{
  uint32_t b00, b01, b02, b10, b11, b12, b20, b21, b22;
  float ix, iy, iz;

  /* m_worldTransform.basis rows at +0x10, +0x20, +0x30 (MSVC x64). */
  memcpy(&b00, body + 0x10, 4);
  memcpy(&b01, body + 0x14, 4);
  memcpy(&b02, body + 0x18, 4);
  memcpy(&b10, body + 0x20, 4);
  memcpy(&b11, body + 0x24, 4);
  memcpy(&b12, body + 0x28, 4);
  memcpy(&b20, body + 0x30, 4);
  memcpy(&b21, body + 0x34, 4);
  memcpy(&b22, body + 0x38, 4);

  if (b00 != 0x3f800000u || b11 != 0x3f800000u || b22 != 0x3f800000u)
    return 0;
  if (((b01 | b02 | b10 | b12 | b20 | b21) & 0x7fffffffu) != 0u)
    return 0;

  /* m_invInertiaLocal at +0x1c0..+0x1c8 (MSVC x64). */
  ix = *(const float *)(body + 0x1c0);
  iy = *(const float *)(body + 0x1c4);
  iz = *(const float *)(body + 0x1c8);
  if (!(fabsf(ix) <= FLT_MAX && fabsf(iy) <= FLT_MAX && fabsf(iz) <= FLT_MAX))
    return 0;

  /* m_invInertiaTensorWorld at +0x130..+0x15f (diagonal +0x130, +0x144, +0x158). */
  memset(body + 0x130, 0, 48u);
  *(float *)(body + 0x130) = ix;
  *(float *)(body + 0x144) = iy;
  *(float *)(body + 0x158) = iz;
  return 1;
}

static inline void sj_srv_bt_set_act_state_inline(uint8_t *body, int32_t new_state)
{
  int32_t cur = *(const int32_t *)(body + 0xf4);
  if ((uint32_t)(cur - 4) > 1u)
    *(int32_t *)(body + 0xf4) = new_state;
}

SJ_SRV_API void sj_srv_bt_update_activation_body(uint8_t *body, float dt,
                                                 uint8_t disable_deact,
                                                 float deact_time)
{
  int32_t state = *(const int32_t *)(body + 0xf4);

  if (((uint32_t)(state - 2) & ~2u) != 0u) {
    float vx = *(const float *)(body + 0x160);
    float vy = *(const float *)(body + 0x164);
    float vz = *(const float *)(body + 0x168);
    float lt = *(const float *)(body + 0x20c);
    float lv2 = vx * vx + vy * vy + vz * vz;
    if (lt * lt > lv2) {
      float wx = *(const float *)(body + 0x170);
      float wy = *(const float *)(body + 0x174);
      float wz = *(const float *)(body + 0x178);
      float at = *(const float *)(body + 0x210);
      float av2 = wx * wx + wy * wy + wz * wz;
      if (at * at > av2) {
        *(float *)(body + 0xf8) += dt;
      } else {
        *(float *)(body + 0xf8) = 0.0f;
        sj_srv_bt_set_act_state_inline(body, 0);
        state = *(const int32_t *)(body + 0xf4);
      }
    } else {
      *(float *)(body + 0xf8) = 0.0f;
      sj_srv_bt_set_act_state_inline(body, 0);
      state = *(const int32_t *)(body + 0xf4);
    }
  }

  if (state == 4)
    return;

  if (!disable_deact && !(deact_time == 0.0f)) {
    if ((uint32_t)(state - 2) <= 1u || *(const float *)(body + 0xf8) > deact_time) {
      if ((*(const uint32_t *)(body + 0xe8) & 3u) != 0u) {
        sj_srv_bt_set_act_state_inline(body, 2);
      } else if (state == 1) {
        sj_srv_bt_set_act_state_inline(body, 3);
      } else if (*(const int32_t *)(body + 0xf4) == 2) {
        *(int32_t *)(body + 0x128) += 2;
        memset(body + 0x160, 0, 32u);
      }
      return;
    }
  }
  sj_srv_bt_set_act_state_inline(body, 1);
}

typedef void (*srv_bt_integ_tr_fn)(void *world, float dt);
typedef void (*srv_bt_upd_inert_fn)(void *body);
typedef void (*srv_bt_upd_act_fn)(void *world, float dt);
typedef void (*srv_bt_proceed_fn)(void *body, const uint8_t *tr);

static srv_bt_integ_tr_fn  g_srv_orig_bt_integ_tr   = NULL;
static srv_bt_upd_inert_fn g_srv_orig_bt_upd_inert  = NULL;
static srv_bt_upd_act_fn   g_srv_orig_bt_upd_act    = NULL;

static void sj_srv_bt_integrate_transforms_hook(void *world_ptr, float dt)
{
  uint8_t *w = (uint8_t *)world_ptr;
  int32_t n = *(const int32_t *)(w + 0x144);
  uint8_t **bodies;
  int32_t i;
  int use_ccd;

  if (n <= 0)
    return;
  if (w[0x17b] != 0u && *(const int32_t *)(w + 0x1ac) > 0) {
    g_srv_orig_bt_integ_tr(world_ptr, dt);
    return;
  }

  bodies = *(uint8_t ***)(w + 0x150);
  use_ccd = (w[0x40] != 0u) ? 1 : 0;

  for (i = 0; i < n; i++) {
    uint8_t *body = bodies[i];
    int32_t act;
    if (i + 2 < n)
      __builtin_prefetch(bodies[i + 2], 1, 1);
    *(float *)(body + 0x118) = 1.0f; /* m_hitFraction = 1.0f */
    act = *(const int32_t *)(body + 0xf4);
    if (act == 5 || act == 2 || ((*(const uint32_t *)(body + 0xe8)) & 3u) != 0u)
      continue;
    if (sj_srv_bt_integrate_body_zero_angvel(body, dt, use_ccd))
      continue;
    {
      uint8_t pred_tr[64];
      if (g_srv_orig_bt_pred_integ)
        g_srv_orig_bt_pred_integ(body, dt, pred_tr);
      else
        ((srv_bt_pred_integ_fn)(g_srv_base + g_srv_rvas->bullet.predict_integrated))(body, dt, pred_tr);
      ((srv_bt_proceed_fn)(g_srv_base + g_srv_rvas->bullet.proceed_to_tr))(body, pred_tr);
    }
  }
}

static void sj_srv_bt_update_inertia_hook(void *body_ptr)
{
  if (sj_srv_bt_update_inertia_tensor_fast((uint8_t *)body_ptr))
    return;
  g_srv_orig_bt_upd_inert(body_ptr);
}

static void sj_srv_bt_update_activation_hook(void *world_ptr, float dt)
{
  uint8_t *w = (uint8_t *)world_ptr;
  int32_t n = *(const int32_t *)(w + 0x144);
  uint8_t **bodies;
  uint8_t disable_deact;
  float deact_time;
  int32_t i;

  if (n <= 0)
    return;
  bodies = *(uint8_t ***)(w + 0x150);
  disable_deact = *(const uint8_t *)(g_srv_base + g_srv_rvas->bullet.disable_deact_b);
  deact_time = *(const float *)(g_srv_base + g_srv_rvas->bullet.deact_time_f32);

  for (i = 0; i < n; i++) {
    uint8_t *body = bodies[i];
    if (i + 2 < n)
      __builtin_prefetch(bodies[i + 2], 1, 1);
    if (!body)
      continue;
    sj_srv_bt_update_activation_body(body, dt, disable_deact, deact_time);
  }
}

static int sj_srv_install_opt18_bt_integ_fast(void)
{
  static const uint8_t sig_integ[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57
  };
  static const uint8_t sig_proceed[5] = {
    0xe9, 0x0b, 0xfa, 0xff, 0xff
  };
  static const uint8_t sig_inert[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x81, 0xec, 0xd8, 0x00,
    0x00, 0x00, 0x0f, 0x29, 0x70, 0xe8, 0x0f, 0x29
  };
  static const uint8_t sig_act[16] = {
    0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x7c,
    0x24, 0x20, 0x41, 0x54, 0x48, 0x83, 0xec, 0x60
  };
  uintptr_t orig = 0;
  int n = 0;

  if (sj_srv_verify_bytes(g_srv_rvas->bullet.proceed_to_tr, sig_proceed, sizeof(sig_proceed),
                          "btRigidBody::proceedToTransform") &&
      sj_srv_install_detour(g_srv_rvas->bullet.integ_transforms, sig_integ, sizeof(sig_integ), 11,
                            (uintptr_t)sj_srv_bt_integrate_transforms_hook, &orig,
                            "btDDW::integrateTransforms")) {
    g_srv_orig_bt_integ_tr = (srv_bt_integ_tr_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.update_inertia, sig_inert, sizeof(sig_inert), 10,
                            (uintptr_t)sj_srv_bt_update_inertia_hook, &orig,
                            "btRigidBody::updateInertiaTensor")) {
    g_srv_orig_bt_upd_inert = (srv_bt_upd_inert_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.update_act_state, sig_act, sizeof(sig_act), 10,
                            (uintptr_t)sj_srv_bt_update_activation_hook, &orig,
                            "btDDW::updateActivationState")) {
    g_srv_orig_bt_upd_act = (srv_bt_upd_act_fn)orig;
    n++;
  }
  return n;
}

#if FL_GAME_BUILD == 765779
/* =========================================================================
** Opt 19: Physics SetShape & Compound Inertia Fast (phys-setshape-fast)
**   - 19A: cPhysicsComponent::SetShape (0x09bc0b) 39B duplicate inertia /
**          setMassProps / updateInertiaTensor elimination (inline CF_STATIC_OBJECT)
**   - 19B: btCompoundShape::calculateLocalInertia (vtable slot 7) cached
**          m_localAabbMin (+0x40), m_localAabbMax (+0x50), m_collisionMargin (+0x6c)
** ========================================================================= */
#else
/* =========================================================================
** Opt 19: Physics SetShape & Compound Inertia Fast (phys-setshape-fast)
**   - 19A: cPhysicsComponent::SetShape 46B duplicate inertia /
**          setMassProps / updateInertiaTensor elimination (inline CF_STATIC_OBJECT)
**   - 19B: btCompoundShape::calculateLocalInertia (vtable slot 7) cached
**          m_localAabbMin (+0x40), m_localAabbMax (+0x50), m_collisionMargin (+0x6c)
** ========================================================================= */
#endif

#ifdef FL_UNIT
SJ_SRV_API uint32_t sj_srv_phys_setshape_fix_flags(uint32_t cur_flags, float mass)
{
  uint32_t flags = cur_flags & ~1u;
  if (mass == 0.0f)
    flags |= 1u;
  return flags;
}
#endif

SJ_SRV_API void sj_srv_bt_compound_calc_inertia(const float local_aabb_min[3],
                                                const float local_aabb_max[3],
                                                float margin, float mass,
                                                float out_inertia[3])
{
  float hx = (local_aabb_max[0] - local_aabb_min[0]) * 0.5f + margin;
  float hy = (local_aabb_max[1] - local_aabb_min[1]) * 0.5f + margin;
  float hz = (local_aabb_max[2] - local_aabb_min[2]) * 0.5f + margin;
  float cx = (local_aabb_max[0] + local_aabb_min[0]) * 0.5f;
  float cy = (local_aabb_max[1] + local_aabb_min[1]) * 0.5f;
  float cz = (local_aabb_max[2] + local_aabb_min[2]) * 0.5f;
  float ax_min = cx - hx, ax_max = cx + hx;
  float ay_min = cy - hy, ay_max = cy + hy;
  float az_min = cz - hz, az_max = cz + hz;
  float lx = (ax_max - ax_min) * 0.5f;
  float ly = (ay_max - ay_min) * 0.5f;
  float lz = (az_max - az_min) * 0.5f;
  float m12 = mass / 12.0f;
  float lx2, ly2, lz2;

  lx = lx + lx;
  ly = ly + ly;
  lz = lz + lz;
  lx2 = lx * lx;
  ly2 = ly * ly;
  lz2 = lz * lz;
  out_inertia[0] = m12 * (ly2 + lz2);
  out_inertia[1] = m12 * (lx2 + lz2);
  out_inertia[2] = m12 * (lx2 + ly2);
}

typedef void (*srv_bt_comp_calc_iner_fn)(const void *shape, float mass, float *out_inertia);
static srv_bt_comp_calc_iner_fn g_srv_orig_bt_comp_calc_iner = NULL;

static void sj_srv_bt_compound_calc_inertia_hook(const void *shape, float mass,
                                                 float *out_inertia)
{
  const uint8_t *s = (const uint8_t *)shape;
  const uintptr_t *vt = *(const uintptr_t *const *)s;
  int32_t n_children = *(const int32_t *)(s + 0x1c);

  if (n_children > 0 &&
      vt[1] == (g_srv_base + g_srv_rvas->bullet.comp_get_aabb) &&
      vt[11] == (g_srv_base + g_srv_rvas->bullet.comp_get_margin)) {
    sj_srv_bt_compound_calc_inertia((const float *)(s + 0x40),
                                    (const float *)(s + 0x50),
                                    *(const float *)(s + 0x6c),
                                    mass, out_inertia);
    return;
  }
  g_srv_orig_bt_comp_calc_iner(shape, mass, out_inertia);
}

static int sj_srv_install_opt19_phys_setshape_fast(void)
{
#if FL_GAME_BUILD == 765779
  static const uint8_t exp_dup_tmpl[39] = {
    0x48, 0x8b, 0x8b, 0x88, 0x00, 0x00, 0x00, /* mov rcx, [rbx+0x88] */
    0x48, 0x8b, 0x01,                         /* mov rax, [rcx] */
    0xff, 0x50, 0x38,                         /* call [rax+0x38] */
    0x48, 0x8b, 0x4b, 0x78,                   /* mov rcx, [rbx+0x78] */
    0x4c, 0x8d, 0x44, 0x24, 0x20,             /* lea r8, [rsp+0x20] */
    0x0f, 0x28, 0xcf,                         /* movaps xmm1, xmm7 */
    0xe8, 0x00, 0x00, 0x00, 0x00,             /* call btRigidBody::setMassProps (computed) */
    0x48, 0x8b, 0x4b, 0x78,                   /* mov rcx, [rbx+0x78] */
    0xe8, 0x00, 0x00, 0x00, 0x00              /* call btRigidBody::updateInertiaTensor (computed) */
#else
  /* Both 768513 targets carry the mass in xmm9, the shape at +0xc8
     and the rigid body at +0xb8. Validate the complete sequence, including
     both function destinations, before selecting this optimization. */
  static const uint8_t exp_dup_tmpl[46] = {
    0x48,0x8b,0x8b,0xc8,0x00,0x00,0x00, 0x48,0x8b,0x01, 0xff,0x50,0x38,
    0x48,0x8b,0x8b,0xb8,0x00,0x00,0x00, 0x4c,0x8d,0x44,0x24,0x20,
    0x41,0x0f,0x28,0xc9, 0xe8,0,0,0,0,
    0x48,0x8b,0x8b,0xb8,0x00,0x00,0x00, 0xe8,0,0,0,0
#endif
  };
#if FL_GAME_BUILD == 765779
  uint8_t exp_dup[39];
#else
  uint8_t exp_dup[sizeof(exp_dup_tmpl)];
#endif
  int32_t rel_mass, rel_upd_iner;
#if FL_GAME_BUILD == 765779
  static const uint8_t patch_dup[39] = {
    0x48, 0x8b, 0x4b, 0x78,                   /* mov rcx, [rbx+0x78] */
    0x8b, 0x81, 0xe8, 0x00, 0x00, 0x00,       /* mov eax, [rcx+0xe8] */
    0x83, 0xe0, 0xfe,                         /* and eax, -2 */
    0x66, 0x0f, 0xef, 0xc0,                   /* pxor xmm0, xmm0 */
    0x0f, 0x2e, 0xf8,                         /* ucomiss xmm7, xmm0 */
    0x7a, 0x05,                               /* jp +5 (NaN -> clear bit 0) */
    0x75, 0x03,                               /* jne +3 */
    0x83, 0xc8, 0x01,                         /* or eax, 1 */
    0x89, 0x81, 0xe8, 0x00, 0x00, 0x00,       /* mov [rcx+0xe8], eax */
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90        /* 6 NOPs */
#else
  static const uint8_t patch_dup[46] = {
    0x48,0x8b,0x8b,0xb8,0x00,0x00,0x00,      /* rcx = component->body */
    0x8b,0x81,0xe8,0x00,0x00,0x00, 0x83,0xe0,0xfe,
    0x66,0x0f,0xef,0xc0, 0x44,0x0f,0x2e,0xc8, /* compare xmm9 to zero */
    0x7a,0x05, 0x75,0x03, 0x83,0xc8,0x01,   /* unordered or nonzero stays dynamic */
    0x89,0x81,0xe8,0x00,0x00,0x00,
    0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90
#endif
  };
  uintptr_t orig = 0;
  int n = 0;

  /* Both rel32 destinations matter when replacing the entire sequence. */
  memcpy(exp_dup, exp_dup_tmpl, sizeof(exp_dup));
  rel_mass = (int32_t)((intptr_t)g_srv_rvas->bullet.set_mass_props -
#if FL_GAME_BUILD == 765779
                       (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 30));
  memcpy(exp_dup + 26, &rel_mass, 4);
#else
                       (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 34));
  memcpy(exp_dup + 30, &rel_mass, 4);
#endif
  rel_upd_iner = (int32_t)((intptr_t)g_srv_rvas->bullet.update_inertia -
#if FL_GAME_BUILD == 765779
                           (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 39));
  memcpy(exp_dup + 35, &rel_upd_iner, 4);
#else
                           (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 46));
  memcpy(exp_dup + 42, &rel_upd_iner, 4);
#endif

  if (sj_srv_patch_bytes(g_srv_rvas->bullet.phys_setshape_dup, exp_dup,
                                sizeof(exp_dup), 0, patch_dup, sizeof(patch_dup),
                                "cPhysics::SetShape_dup"))
    n++;

  if (sj_srv_verify_vtable_slot(g_srv_rvas->bullet.comp_shape_vtbl, 1,
                                g_srv_rvas->bullet.comp_get_aabb, "btCompound::getAabb") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.comp_shape_vtbl, 11,
                                g_srv_rvas->bullet.comp_get_margin, "btCompound::getMargin") &&
      sj_srv_patch_vtable_slot(g_srv_rvas->bullet.comp_shape_vtbl, 7,
                               g_srv_rvas->bullet.comp_calc_iner,
                               (uintptr_t)sj_srv_bt_compound_calc_inertia_hook,
                               &orig, "btCompound::calcLocalInertia")) {
    g_srv_orig_bt_comp_calc_iner = (srv_bt_comp_calc_iner_fn)orig;
    n++;
  }
  return n;
}

/* =========================================================================
** Opt 20: Bullet Physics Wave 5 (bt-phys-w5, MSVC x64)
**   - 20A: btDiscreteDynamicsWorld::predictUnconstrainedMotion (vtable slot 22)
**          powf skip + memo + inline zero-angVel predictIntegratedTransform
**   - 20B: cEntityManager::UpdateEntityPosition (0x117810) root fast path +
**          SpatialHash::UpdateEntityPosition (0x116880) O(1) same-cell skip
**   - 20C: btDbvtBroadphase::collide cleanup loop (0x391c88 -> 0x391d17)
**          SSE2 AABB overlap + branchless modular increment (eliminates idiv)
** ========================================================================= */

SJ_SRV_API int sj_srv_bt_predict_unconstrained_body(uint8_t *body, float dt,
                                                    SjSrvBtDampCache *dc)
{
  float avx, avy, avz, lin_damp, ang_damp;

  if (!body || !dc)
    return 0;
  /* MSVC m_additionalDamping (+0x1f8) -> delegate to stock applyDamping. */
  if (body[0x1f8] != 0u)
    return 0;
  if (!(dt >= 0.0f && dt < 1e30f))
    return 0;
  avx = *(const float *)(body + 0x170);
  avy = *(const float *)(body + 0x174);
  avz = *(const float *)(body + 0x178);
  if (avx != 0.0f || avy != 0.0f || avz != 0.0f)
    return 0;

  /* MSVC m_linearDamping (+0x1f0), m_angularDamping (+0x1f4). */
  lin_damp = *(const float *)(body + 0x1f0);
  ang_damp = *(const float *)(body + 0x1f4);
  if (!(lin_damp >= 0.0f && lin_damp <= 1.0f) ||
      !(ang_damp >= 0.0f && ang_damp <= 1.0f))
    return 0;

  if (lin_damp != 0.0f) {
    float f = sj_srv_bt_damping_factor_cached(dc, lin_damp, dt);
    *(float *)(body + 0x160) *= f;
    *(float *)(body + 0x164) *= f;
    *(float *)(body + 0x168) *= f;
  }
  return sj_srv_bt_predict_integrated_zero_angvel(body, dt, body + 0x50);
}

/* Opt 25 (Opt 74B-1): Check whether every child in MSVC ent+0x88..0x90 is a
   transformless, lightless classified child (e.g., inventoryitem_classified)
   skipped by UpdateWorldTransform (0x089573: ch+0x1d8 == NULL) and free of
   grandchildren, platform children, light/scene node (+0x1e8), and platform_walk tag. */
SJ_SRV_API int sj_srv_ent_children_all_classified(const uint8_t *ent)
{
  void *const *cbeg;
  void *const *cend;
  void *const *it;
  if (!ent) return 0;
  cbeg = *(void *const *const *)(ent + 0x88);
  cend = *(void *const *const *)(ent + 0x90);
  if (cbeg == cend) return 1;
  if (!cbeg || cend < cbeg) return 0;
  for (it = cbeg; it < cend; it++) {
    const uint8_t *ch = (const uint8_t *)(*it);
    const SjMsvcTagSet *ts;
    if (!ch || ch[0x20c] != 0u)
      return 0;
    if (*(const void *const *)(ch + 0x1d8) != NULL) /* mTransform */
      return 0;
    if (*(const void *const *)(ch + 0x88) != *(const void *const *)(ch + 0x90)) /* grandchildren */
      return 0;
    if (*(const void *const *)(ch + 0xb0) != *(const void *const *)(ch + 0xb8)) /* platform children */
      return 0;
    if (*(const void *const *)(ch + 0x1e8) != NULL) /* mLight / mSceneNode */
      return 0;
    ts = (const SjMsvcTagSet *)(ch + 0x150);
    if (ts->count > 0u) {
      if (!ts->data || sj_srv_tagset_has_tag(ts->data, ts->count, SRV_TAG_HASH_PLATFORM_WALK))
        return 0;
    }
  }
  return 1;
}

/* When synchronizing directly from Bullet the same child checks were
 * performed immediately before translation, without a host callback. */
static inline int fl_em_move_rules(const uint8_t *ent,uint8_t em_wake_enabled,
                                   float dx,float dy,float dz) {
  const SjMsvcTagSet *ts;
  /* MSVC map/ocean node (+0x1e8) & inactive byte (+0x1c4). */
  if (*(const void *const *)(ent + 0x1e8) != NULL && ent[0x1c4] == 0u)
    return 0;
  if (em_wake_enabled != 0u) {
    float dist_sq = dx * dx + dy * dy + dz * dz;
    if (!(dist_sq <= 1.0f))
      return 0;
  }
  ts = (const SjMsvcTagSet *)(ent + 0x150);
  if (ts->count > 0u) {
    if (!ts->data || sj_srv_tagset_has_tag(ts->data, ts->count, SRV_TAG_HASH_PLATFORM_WALK))
      return 0;
  }
  return 1;
}

SJ_SRV_API int sj_srv_em_update_pos_can_fast(const uint8_t *ent,
                                             uint8_t em_wake_enabled,
                                             float dx, float dy, float dz)
{
  if (!ent)
    return 0;
  /* MSVC cEntity: platform children (+0xb0/+0xb8), children (+0x88/+0x90). */
  if (*(const void *const *)(ent + 0xb0) != *(const void *const *)(ent + 0xb8))
    return 0;
  if (*(const void *const *)(ent + 0x88) != *(const void *const *)(ent + 0x90) &&
      !sj_srv_ent_children_all_classified(ent))
    return 0;
  return fl_em_move_rules(ent,em_wake_enabled,dx,dy,dz);
}

SJ_SRV_API int sj_srv_bt_dbvt_aabb_overlap_sse2(const float a_min[4],
                                                const float a_max[4],
                                                const float b_min[4],
                                                const float b_max[4])
{
  __m128 amin = _mm_loadu_ps(a_min);
  __m128 amax = _mm_loadu_ps(a_max);
  __m128 bmin = _mm_loadu_ps(b_min);
  __m128 bmax = _mm_loadu_ps(b_max);
  __m128 sep = _mm_or_ps(_mm_cmpnge_ps(amax, bmin),
                         _mm_cmpnge_ps(bmax, amin));
  return (_mm_movemask_ps(sep) & 0x7) == 0 ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_bt_dbvt_next_idx(int32_t idx, int32_t cnt)
{
  if (cnt <= 0)
    return 0;
  idx++;
  return (idx >= cnt) ? 0 : idx;
}

typedef void (*srv_bt_pred_uncon_fn)(void *world, float dt);
typedef void (*srv_em_upd_pos_fn)(void *em, void *ent,
                                  const float *old_pos, const float *new_pos);
typedef void (*srv_sh_upd_pos_fn)(void *sh, void *ent, const float *xz);

static srv_bt_pred_uncon_fn g_srv_orig_bt_pred_uncon = NULL;
static srv_em_upd_pos_fn    g_srv_orig_em_upd_pos    = NULL;
static srv_sh_upd_pos_fn    g_srv_orig_sh_upd_pos    = NULL;
static SjSrvBtDampCache     g_srv_bt_pred_damp_cache;

static void sj_srv_bt_predict_uncon_hook(void *world, float dt)
{
  uint8_t *w = (uint8_t *)world;
  int32_t n, i;
  uint8_t **bodies;
  srv_bt_apply_damp_fn apply_damp;
  srv_bt_pred_integ_fn pred_tr;

  if (!w) {
    g_srv_orig_bt_pred_uncon(world, dt);
    return;
  }
  n = *(const int32_t *)(w + 0x144);
  if (n <= 0)
    return;
  bodies = *(uint8_t ***)(w + 0x150);
  if (!bodies)
    return;
  apply_damp = g_srv_orig_bt_apply_damp
      ? g_srv_orig_bt_apply_damp
      : (srv_bt_apply_damp_fn)(g_srv_base + g_srv_rvas->bullet.apply_damping);
  pred_tr = g_srv_orig_bt_pred_integ
      ? g_srv_orig_bt_pred_integ
      : (srv_bt_pred_integ_fn)(g_srv_base + g_srv_rvas->bullet.predict_integrated);

  for (i = 0; i < n; i++) {
    uint8_t *body = bodies[i];
    if (i + 2 < n)
      __builtin_prefetch(bodies[i + 2], 1, 1);
    if (!body || ((*(const uint32_t *)(body + 0xe8)) & 3u) != 0u)
      continue;
    if (!sj_srv_bt_predict_unconstrained_body(body, dt, &g_srv_bt_pred_damp_cache)) {
      apply_damp(body, dt);
      pred_tr(body, dt, body + 0x50);
    }
  }
}

/* A second mod may wrap the entity manager after startup. Only join our
 * own still-installed entry, with no position listener between the two
 * stages. Split page entries and unknown owners stay on the normal route. */
static const FlChange *fl_em_site;
static inline int fl_em_is_ours(const uint8_t *entry) {
  return fl_em_site && fl_em_site->address==entry && fl_em_site->length==10 &&
         g_srv_orig_em_upd_pos && !memcmp(entry,fl_em_site->after,10);
}
static inline void fl_sh_update_at(void *sh_ptr,void *ent,const float *xz,
                                   int32_t cx,int32_t cz) {
  const uint8_t *sh=(const uint8_t *)sh_ptr;
  /* MSVC std::map<cEntity*, pair<int,int>> has unique pointer keys.
   * A match can be consumed immediately. Don't keep any pointer beyond
   * this lookup because the host owns all tree nodes and rotations. */
  const uint8_t *head=*(const uint8_t *const *)(sh+0x28);
  if (head) {
    const uint8_t *node=*(const uint8_t *const *)(head+8);
    while (node[0x29]==0u) {
      uintptr_t key=*(const uintptr_t *)(node+0x18);
      if (key==(uintptr_t)ent) {
        uint64_t packed=*(const uint64_t *)(node+0x20);
        if ((int32_t)packed==cx && (int32_t)(packed>>32)==cz)return;
        break;
      }
      node=*(const uint8_t *const *)(node+(key<(uintptr_t)ent ? 0x10 : 0));
    }
  }
  g_srv_fe_cell_epoch++;
  g_srv_orig_sh_upd_pos(sh_ptr, ent, xz);
}

static void sj_srv_sh_update_ent_pos_hook(void *sh,void *ent,const float *xz) {
  if (!sh || !ent || !xz) {
    g_srv_orig_sh_upd_pos(sh,ent,xz);
    return;
  }
  float sz=*(const float *)((const uint8_t *)sh+0x38);
  if (sz>0.f && isfinite(sz)) {
    float x=xz[0]/sz,z=xz[1]/sz;
    if (fabsf(x)<2147483648.f && fabsf(z)<2147483648.f) {
      fl_sh_update_at(sh,ent,xz,(int32_t)floorf(x),(int32_t)floorf(z));
      return;
    }
  }
  ++g_srv_fe_cell_epoch;
  g_srv_orig_sh_upd_pos(sh,ent,xz);
}
static inline void fl_em_position(void *em,void *ent,const float *old_pos,
                                  const float *new_pos,int marked,FlGridPoint grid)
{
  static const float k_eps = 1.1920928955078125e-07f; /* FLT_EPSILON */
  uint8_t *m = (uint8_t *)em;
  uint8_t *e = (uint8_t *)ent;
  float dx, dy, dz;

  if (!m || !e || !old_pos || !new_pos) {
    g_srv_fe_cell_epoch++;
    g_srv_orig_em_upd_pos(em, ent, old_pos, new_pos);
    return;
  }
  if (e[0x1c9] == 0u)
    return;
  dx = new_pos[0] - old_pos[0];
  dy = new_pos[1] - old_pos[1];
  dz = new_pos[2] - old_pos[2];
  if (fabsf(dx) <= k_eps && fabsf(dy) <= k_eps && fabsf(dz) <= k_eps)
    return;

  if (!marked)
    grid=fl_note_move(old_pos[0],old_pos[2],new_pos[0],new_pos[2],g_srv_fe_last_cell_sz);
  if (g_srv_orig_sh_upd_pos &&
      (marked ? fl_em_move_rules(e,m[0x268],dx,dy,dz) :
                sj_srv_em_update_pos_can_fast(e,m[0x268],dx,dy,dz))) {
    void *sh = *(void **)(m + 0x208);
    if (sh) {
      float xz[2];
      xz[0] = *(const float *)(e + 0x200);
      xz[1] = *(const float *)(e + 0x208);
      if (grid.x!=INT32_MIN && *(const float *)((const uint8_t *)sh+0x38)==g_srv_fe_last_cell_sz &&
          (marked || (xz[0]==new_pos[0] && xz[1]==new_pos[2]))) {
        ++fl_motion_reused;
        fl_sh_update_at(sh,ent,xz,grid.x,grid.z);
      } else {
        sj_srv_sh_update_ent_pos_hook(sh,ent,xz);
      }
      return;
    }
  }
  g_srv_orig_em_upd_pos(em, ent, old_pos, new_pos);
}

static void sj_srv_em_update_ent_pos_hook(void *em,void *ent,
                                          const float *old_pos,const float *new_pos) {
  fl_em_position(em,ent,old_pos,new_pos,0,(FlGridPoint){0,0});
}

static void sj_srv_bt_dbvt_cleanup_pairs(uint8_t *bp, uint8_t *pc_arr,
                                         void *disp, int32_t num_clean)
{
  typedef void (*rem_pair_fn)(void *pc, void *p0, void *p1, void *disp);
  int32_t cnt = *(const int32_t *)(pc_arr + 0x04);
  int32_t cid = *(const int32_t *)(bp + 0x114);
  int32_t done = 0;
  int32_t idx;

  if (cnt <= 0) {
    *(int32_t *)(bp + 0x114) = 0;
    return;
  }
  if (num_clean <= 0) {
    *(int32_t *)(bp + 0x114) = (cid + num_clean) % cnt;
    return;
  }

  idx = cid % cnt;
  if (idx < 0) idx += cnt;

  while (done < num_clean) {
    uint8_t *pairs = *(uint8_t **)(pc_arr + 0x10);
    uint8_t *pair = pairs + (size_t)idx * 0x20u;
    uint8_t *p0 = *(uint8_t **)(pair + 0x00);
    uint8_t *p1 = *(uint8_t **)(pair + 0x08);
    const uint8_t *n0 = *(const uint8_t *const *)(p0 + 0x40);
    const uint8_t *n1 = *(const uint8_t *const *)(p1 + 0x40);
    int32_t next_idx = sj_srv_bt_dbvt_next_idx(idx, cnt);
    if (done + 1 < num_clean) {
      uint8_t *npair = pairs + (size_t)next_idx * 0x20u;
      __builtin_prefetch(npair, 0, 1);
      __builtin_prefetch(*(void *const *)(npair + 0x00), 0, 1);
      __builtin_prefetch(*(void *const *)(npair + 0x08), 0, 1);
    }
    if (sj_srv_bt_dbvt_aabb_overlap_sse2(
            (const float *)(n0 + 0x00), (const float *)(n0 + 0x10),
            (const float *)(n1 + 0x00), (const float *)(n1 + 0x10))) {
      done++;
      idx = next_idx;
    } else {
      void *pc = *(void **)(bp + 0xe0);
      void *const *pc_vtbl = *(void *const *const *)pc;
      /* MSVC btOverlappingPairCache::removeOverlappingPair is vtbl slot 2 (+0x10). */
      ((rem_pair_fn)pc_vtbl[2])(pc, p0, p1, disp);
      num_clean--;
      cnt = *(const int32_t *)(pc_arr + 0x04);
      if (done >= num_clean || cnt <= 0)
        break;
      cid = *(const int32_t *)(bp + 0x114);
      idx = (cid + done) % cnt;
      if (idx < 0) idx += cnt;
    }
  }
  if (cnt <= 0) {
    *(int32_t *)(bp + 0x114) = 0;
  } else {
    cid = *(const int32_t *)(bp + 0x114);
    *(int32_t *)(bp + 0x114) = (cid + num_clean) % cnt;
  }
}

static int sj_srv_install_opt20_bt_phys_w5(void)
{
  static const uint8_t sig_pred_u[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x18, 0x56, 0x48, 0x83,
    0xec, 0x30, 0x33, 0xdb, 0x0f, 0x29, 0x74, 0x24
  };
  static const uint8_t sig_em_pos[16] = {
    0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83,
    0xec, 0x30, 0x80, 0xba, 0xc9, 0x01, 0x00, 0x00
  };
  static const uint8_t sig_sh_pos[16] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57
  };
  static const uint8_t sig_dbvt_cln[16] = {
    0x85, 0xf6, 0x7e, 0x6a, 0x0f, 0x1f, 0x40, 0x00,
    0x8b, 0x87, 0x14, 0x01, 0x00, 0x00, 0x03, 0xc3
  };
  uintptr_t orig = 0;
  int n = 0;

  memset(&g_srv_bt_pred_damp_cache, 0, sizeof(g_srv_bt_pred_damp_cache));

  /* 20A: btDiscreteDynamicsWorld::predictUnconstrainedMotion (vtable 0x4b9470 slot 22) */
  if (sj_srv_verify_bytes(g_srv_rvas->bullet.pred_uncon, sig_pred_u, sizeof(sig_pred_u),
                          "btDDW::predictUnconstrainedMotion") &&
      sj_srv_patch_vtable_slot(g_srv_rvas->bullet.ddw_vtable, 22, g_srv_rvas->bullet.pred_uncon,
                               (uintptr_t)sj_srv_bt_predict_uncon_hook, &orig,
                               "btDDW::predictUnconVt")) {
    g_srv_orig_bt_pred_uncon = (srv_bt_pred_uncon_fn)orig;
    n++;
  }

  /* 20B: SpatialHash::UpdateEntityPosition + cEntityManager::UpdateEntityPosition */
  orig = 0;
  if ((fl_flags&32) && sj_srv_install_detour(g_srv_rvas->spatial.sh_upd_ent_pos, sig_sh_pos, sizeof(sig_sh_pos), 10,
                            (uintptr_t)sj_srv_sh_update_ent_pos_hook, &orig,
                            "SpatialHash::UpdateEntityPosition")) {
    g_srv_orig_sh_upd_pos = (srv_sh_upd_pos_fn)orig;
    orig = 0;
    if (sj_srv_install_detour(g_srv_rvas->spatial.em_upd_ent_pos, sig_em_pos, sizeof(sig_em_pos), 10,
                              (uintptr_t)sj_srv_em_update_ent_pos_hook, &orig,
                              "cEntityManager::UpdateEntityPosition")) {
      g_srv_orig_em_upd_pos = (srv_em_upd_pos_fn)orig;
      fl_em_site=fl_count>0 ? &fl_plan[fl_count-1] : NULL;
      n++;
    }
  }

  /* 20C: btDbvtBroadphase::collide SSE2 cleanup mid-jmp trampoline (0x391c88 -> 0x391d17) */
  if (sj_srv_verify_bytes(g_srv_rvas->bullet.dbvt_clean_site, sig_dbvt_cln,
                          sizeof(sig_dbvt_cln), "btDbvt::cleanup_site")) {
    uint8_t *stub = sj_srv_alloc_island_bytes(64);
    if (stub) {
      uint8_t *site = (uint8_t *)(g_srv_base + g_srv_rvas->bullet.dbvt_clean_site);
      intptr_t rel = (intptr_t)(stub - (site + 5));
      if (rel >= INT32_MIN && rel <= INT32_MAX) {
        uintptr_t fn_addr = (uintptr_t)sj_srv_bt_dbvt_cleanup_pairs;
        uintptr_t end_addr = g_srv_base + g_srv_rvas->bullet.dbvt_clean_end;
        int32_t rel32 = (int32_t)rel;
        uint8_t jmp8[8];
        memset(stub, 0x90, 64);
        /* Win64 ABI trampoline: save rbx, align rsp & reserve 32B shadow space,
           call sj_srv_bt_dbvt_cleanup_pairs(rdi, rbp, r13, esi), restore & jmp end. */
        stub[0] = 0x53;                                     /* push rbx */
        stub[1] = 0x48; stub[2] = 0x89; stub[3] = 0xe3;     /* mov rbx, rsp */
        stub[4] = 0x48; stub[5] = 0x83; stub[6] = 0xe4; stub[7] = 0xf0; /* and rsp, -16 */
        stub[8] = 0x48; stub[9] = 0x83; stub[10] = 0xec; stub[11] = 0x20; /* sub rsp, 0x20 */
        stub[12] = 0x48; stub[13] = 0x89; stub[14] = 0xf9;  /* mov rcx, rdi */
        stub[15] = 0x48; stub[16] = 0x89; stub[17] = 0xea;  /* mov rdx, rbp */
        stub[18] = 0x4d; stub[19] = 0x89; stub[20] = 0xe8;  /* mov r8, r13 */
        stub[21] = 0x41; stub[22] = 0x89; stub[23] = 0xf1;  /* mov r9d, esi */
        stub[24] = 0x48; stub[25] = 0xb8;                   /* movabs rax, fn_addr */
        memcpy(stub + 26, &fn_addr, sizeof(fn_addr));
        stub[34] = 0xff; stub[35] = 0xd0;                   /* call rax */
        stub[36] = 0x48; stub[37] = 0x89; stub[38] = 0xdc;  /* mov rsp, rbx */
        stub[39] = 0x5b;                                    /* pop rbx */
        stub[40] = 0xff; stub[41] = 0x25;                   /* jmp [rip+0] -> end_addr */
        stub[42] = 0x00; stub[43] = 0x00; stub[44] = 0x00; stub[45] = 0x00;
        memcpy(stub + 46, &end_addr, sizeof(end_addr));
        FlushInstructionCache(GetCurrentProcess(), stub, 64);

        jmp8[0] = 0xe9;
        memcpy(jmp8 + 1, &rel32, 4);
        jmp8[5] = 0x90; jmp8[6] = 0x90; jmp8[7] = 0x90;
        if (sj_srv_patch_bytes(g_srv_rvas->bullet.dbvt_clean_site, sig_dbvt_cln,
                               sizeof(sig_dbvt_cln), 0, jmp8, sizeof(jmp8),
                               "btDbvt::cleanup_midjmp"))
          n++;
      }
    }
  }
  return n;
}

/* =========================================================================
** Opt 21: Physics In-Place Collision Mask/Group Update (phys-mask-inplace,
**         R30B Opt 73A) — eliminates RemoveFromWorld + AddToWorld O(N) pair
**         teardown & btDbvt remove/reinsert churn on mask/group toggles.
** ========================================================================= */

SJ_SRV_API int sj_srv_phys_mask_pair_matches(int16_t g0, int16_t m0,
                                             int16_t g1, int16_t m1)
{
  return ((((uint16_t)g0 & (uint16_t)m1) != 0u) &&
          (((uint16_t)g1 & (uint16_t)m0) != 0u)) ? 1 : 0;
}

SJ_SRV_API int sj_srv_phys_mask_inplace_plan(int16_t old_grp, int16_t old_msk,
                                             int16_t new_grp, int16_t new_msk,
                                             int *out_bits_cleared,
                                             int *out_bits_added)
{
  uint16_t og = (uint16_t)old_grp, om = (uint16_t)old_msk;
  uint16_t ng = (uint16_t)new_grp, nm = (uint16_t)new_msk;
  int cleared = (((og & (uint16_t)~ng) != 0u) || ((om & (uint16_t)~nm) != 0u)) ? 1 : 0;
  int added   = (((ng & (uint16_t)~og) != 0u) || ((nm & (uint16_t)~om) != 0u)) ? 1 : 0;
  if (out_bits_cleared) *out_bits_cleared = cleared;
  if (out_bits_added)   *out_bits_added = added;
  return (cleared || added) ? 1 : 0;
}

/* Stack-based SSE2 btDbvt::collideTV matching 0x3905d0..0x390839 (btDbvtNode:
   +0x00=min[4], +0x10=max[4], +0x28=childs[0]/data, +0x30=childs[1]). */
SJ_SRV_API int sj_srv_bt_dbvt_collide_tv_sse2(const uint8_t *root,
                                              const uint8_t *self_proxy,
                                              const uint8_t *self_leaf,
                                              const float q_min[4],
                                              const float q_max[4],
                                              int32_t prev_gid,
                                              int check_filter,
                                              void **out_other_proxies,
                                              int max_out)
{
  const uint8_t *stack[256];
  int sp = 0;
  int cnt = 0;
  uint16_t s_grp, s_msk;
  int32_t self_uid;
  __m128 qmin, qmax;

  if (!root || !self_proxy || !q_min || !q_max)
    return 0;

  s_grp = *(const uint16_t *)(self_proxy + 0x08);
  s_msk = *(const uint16_t *)(self_proxy + 0x0a);
  self_uid = *(const int32_t *)(self_proxy + 0x18);
  qmin = _mm_loadu_ps(q_min);
  qmax = _mm_loadu_ps(q_max);

  stack[sp++] = root;
  while (sp > 0) {
    const uint8_t *nd = stack[--sp];
    __m128 nmin = _mm_loadu_ps((const float *)(nd + 0x00));
    __m128 nmax = _mm_loadu_ps((const float *)(nd + 0x10));
    __m128 sep = _mm_or_ps(_mm_cmpnge_ps(qmax, nmin),
                           _mm_cmpnge_ps(nmax, qmin));
    if ((_mm_movemask_ps(sep) & 0x7) != 0)
      continue;

    if (*(const void *const *)(nd + 0x30) != NULL) {
      if (sp + 2 > 256)
        return -1;
      stack[sp++] = *(const uint8_t *const *)(nd + 0x28);
      stack[sp++] = *(const uint8_t *const *)(nd + 0x30);
    } else if (nd != self_leaf) {
      uint8_t *other = *(uint8_t *const *)(nd + 0x28);
      if (!other || other == self_proxy)
        continue;
      {
        int32_t other_uid = *(const int32_t *)(other + 0x18);
        if (other_uid > prev_gid && self_uid <= other_uid)
          continue;
      }
      if (check_filter) {
        uint16_t o_grp = *(const uint16_t *)(other + 0x08);
        uint16_t o_msk = *(const uint16_t *)(other + 0x0a);
        if ((s_grp & o_msk) == 0u || (o_grp & s_msk) == 0u)
          continue;
      }
      if (cnt >= max_out)
        return -1;
      out_other_proxies[cnt++] = other;
    }
  }
  return cnt;
}

typedef void *(*sj_srv_add_pair_fn)(void *pc, void *p0, void *p1);

static void sj_srv_bt_dbvt_collide_fallback(const uint8_t *root,
                                            uint8_t *self_proxy,
                                            const uint8_t *self_leaf,
                                            int16_t old_grp, int16_t old_msk,
                                            void *pc, sj_srv_add_pair_fn add_fn)
{
  const uint8_t *stack_buf[512];
  const uint8_t **stack = stack_buf;
  int sp = 0, cap = 512, heap = 0;
  __m128 qmin = _mm_loadu_ps((const float *)(self_leaf + 0x00));
  __m128 qmax = _mm_loadu_ps((const float *)(self_leaf + 0x10));

  stack[sp++] = root;
  while (sp > 0) {
    const uint8_t *nd = stack[--sp];
    __m128 nmin = _mm_loadu_ps((const float *)(nd + 0x00));
    __m128 nmax = _mm_loadu_ps((const float *)(nd + 0x10));
    __m128 sep = _mm_or_ps(_mm_cmpnge_ps(qmax, nmin),
                           _mm_cmpnge_ps(nmax, qmin));
    if ((_mm_movemask_ps(sep) & 0x7) != 0)
      continue;
    if (*(const void *const *)(nd + 0x30) != NULL) {
      if (sp + 2 > cap) {
        int ncap = cap * 2;
        const uint8_t **ns = heap
            ? (const uint8_t **)realloc(stack, (size_t)ncap * sizeof(void *))
            : (const uint8_t **)malloc((size_t)ncap * sizeof(void *));
        if (!ns)
          break;
        if (!heap)
          memcpy(ns, stack_buf, (size_t)sp * sizeof(void *));
        stack = ns;
        cap = ncap;
        heap = 1;
      }
      stack[sp++] = *(const uint8_t *const *)(nd + 0x28);
      stack[sp++] = *(const uint8_t *const *)(nd + 0x30);
    } else if (nd != self_leaf) {
      uint8_t *other = *(uint8_t *const *)(nd + 0x28);
      if (other && other != self_proxy) {
        int16_t o_grp = *(const int16_t *)(other + 0x08);
        int16_t o_msk = *(const int16_t *)(other + 0x0a);
        if (!sj_srv_phys_mask_pair_matches(old_grp, old_msk, o_grp, o_msk))
          (void)add_fn(pc, self_proxy, other);
      }
    }
  }
  if (heap)
    free(stack);
}

static int sj_srv_phys_update_proxy_inplace(uint8_t *comp, uint8_t *body,
                                            uint8_t *proxy, int stays_in_world)
{
  uint8_t *pw, *dw, *bp, *pc;
  void *disp;
  const uint8_t *leaf;
  int16_t old_grp, old_msk, new_grp, new_msk;
  int bits_cleared = 0, bits_added = 0;

  if (!stays_in_world || !g_srv_orig_bt_add || !g_srv_orig_bt_rm)
    return 0;
  if (*(void *const *)(comp + FL_PH_CONSTRAINT) != NULL)
    return 0; /* mConstraint present -> stock path */
  if ((*(const int32_t *)(body + 0xe8) & 1) != 0)
    return 0; /* CF_STATIC_OBJECT (+0xe8 on MSVC!) -> stock path */

  pw = *(uint8_t **)(comp + FL_PH_WORLD);
  if (!pw) return 0;
  dw = *(uint8_t **)(pw + 0x30);
  if (!dw) return 0;
  bp = *(uint8_t **)(dw + 0x60);
  if (!bp || *(void **)bp != (void *)(g_srv_base + g_srv_rvas->bullet.dbvt_bp_vtbl))
    return 0;
  pc = *(uint8_t **)(bp + 0xe0);
  if (!pc || *(void **)pc != (void *)(g_srv_base + g_srv_rvas->bullet.cache_vtable))
    return 0;
  if (*(void *const *)(pc + 0x28) != NULL)
    return 0; /* custom m_overlapFilterCallback -> stock path */
  disp = *(void **)(dw + 0x28);
  if (!disp) return 0;
  leaf = *(const uint8_t *const *)(proxy + 0x40);
  if (!leaf) return 0;

  old_grp = *(const int16_t *)(proxy + 0x08);
  old_msk = *(const int16_t *)(proxy + 0x0a);
  new_grp = *(const int16_t *)(comp + FL_PH_GROUP);
  new_msk = (int16_t)((uint16_t)(*(const int16_t *)(comp + FL_PH_MASK)) &
                      (uint16_t)(*(const int16_t *)(comp + FL_PH_COLLIDES)));

  *(int16_t *)(proxy + 0x08) = new_grp;
  *(int16_t *)(proxy + 0x0a) = new_msk;

  if (!sj_srv_phys_mask_inplace_plan(old_grp, old_msk, new_grp, new_msk,
                                     &bits_cleared, &bits_added))
    return 1;

  if (bits_cleared) {
    SjSrvBtHashedCache *cache = (SjSrvBtHashedCache *)pc;
    if (cache->m_size > 0) {
      SjSrvBtAdj *adj = sj_srv_bt_get_sidecar(pc, 1);
      if (!adj) {
        *(int16_t *)(proxy + 0x08) = old_grp;
        *(int16_t *)(proxy + 0x0a) = old_msk;
        return 0;
      }
      if (!adj->valid || adj->tracked_size != cache->m_size) {
        if (!sj_srv_bt_rebuild_sidecar(adj, cache)) {
          *(int16_t *)(proxy + 0x08) = old_grp;
          *(int16_t *)(proxy + 0x0a) = old_msk;
          return 0;
        }
      }
      {
        int32_t uid = sj_srv_bt_proxy_uid(proxy);
        int32_t node = sj_srv_adj_head(adj, uid);
        void *rem_stack[256];
        void **rem_list = rem_stack;
        size_t rem_cnt = 0u, rem_cap = 256u, ri;
        int rem_heap = 0;

        while (node != -1) {
          int32_t next = adj->links[node].next;
          int32_t idx = node >> 1;
          if (idx < 0 || idx >= cache->m_size) {
            adj->valid = 0;
            if (rem_heap) free(rem_list);
            *(int16_t *)(proxy + 0x08) = old_grp;
            *(int16_t *)(proxy + 0x0a) = old_msk;
            return 0;
          }
          {
            void *p0 = cache->m_data[idx].p0;
            void *p1 = cache->m_data[idx].p1;
            uint8_t *other = (uint8_t *)((p0 == proxy) ? p1 : p0);
            if (other) {
              int16_t o_grp = *(const int16_t *)(other + 0x08);
              int16_t o_msk = *(const int16_t *)(other + 0x0a);
              if (!sj_srv_phys_mask_pair_matches(new_grp, new_msk, o_grp, o_msk)) {
                if (rem_cnt == rem_cap) {
                  size_t ncap = rem_cap * 2u;
                  void **nl = rem_heap
                      ? (void **)realloc(rem_list, ncap * sizeof(void *))
                      : (void **)malloc(ncap * sizeof(void *));
                  if (!nl) {
                    if (rem_heap) free(rem_list);
                    *(int16_t *)(proxy + 0x08) = old_grp;
                    *(int16_t *)(proxy + 0x0a) = old_msk;
                    return 0;
                  }
                  if (!rem_heap)
                    memcpy(nl, rem_stack, rem_cnt * sizeof(void *));
                  rem_list = nl;
                  rem_cap = ncap;
                  rem_heap = 1;
                }
                rem_list[rem_cnt++] = other;
              }
            }
          }
          node = next;
        }
        if (rem_cnt > 0u) {
          int32_t *g_overlap = (int32_t *)(g_srv_base + g_srv_rvas->bullet.g_overlapping);
          for (ri = 0u; ri < rem_cnt; ri++) {
            int32_t prev_sz = cache->m_size;
            (void)sj_srv_bt_rm_hook(pc, proxy, rem_list[ri], disp);
            if (cache->m_size < prev_sz)
              *g_overlap -= 1;
          }
        }
        if (rem_heap)
          free(rem_list);
      }
    }
  }

  if (bits_added) {
    int32_t stage = *(const int32_t *)(proxy + 0x58);
    int defer = (bp[0x11d] != 0u) ? 1 : 0;
    if (!defer || stage >= 2) {
      const uint8_t *roots[2];
      void *cand[512];
      int t_start = defer ? 1 : 0;
      int t;
      /* MSVC vtable slot 1 (+0x08) = btHashedOverlappingPairCache::addOverlappingPair */
      sj_srv_add_pair_fn add_fn =
          (sj_srv_add_pair_fn)(*(void *const *const *)pc)[0x08 / sizeof(void *)];
      roots[0] = *(const uint8_t *const *)(bp + 0x08);
      roots[1] = *(const uint8_t *const *)(bp + 0x68);
      for (t = t_start; t < 2; t++) {
        int r, k;
        if (!roots[t]) continue;
        r = sj_srv_bt_dbvt_collide_tv_sse2(
            roots[t], proxy, leaf,
            (const float *)(leaf + 0x00), (const float *)(leaf + 0x10),
            INT32_MAX, 1, cand, 512);
        if (r >= 0) {
          for (k = 0; k < r; k++) {
            uint8_t *other = (uint8_t *)cand[k];
            int16_t o_grp = *(const int16_t *)(other + 0x08);
            int16_t o_msk = *(const int16_t *)(other + 0x0a);
            if (!sj_srv_phys_mask_pair_matches(old_grp, old_msk, o_grp, o_msk))
              (void)add_fn(pc, proxy, other);
          }
        } else {
          sj_srv_bt_dbvt_collide_fallback(roots[t], proxy, leaf,
                                          old_grp, old_msk, pc, add_fn);
        }
      }
    }
  }
  return 1;
}

static inline void sj_srv_phys_apply_filter_change(uint8_t *comp)
{
  typedef void (*phys_world_fn)(void *comp);
  uint8_t *body = *(uint8_t **)(comp + FL_PH_BODY);
  uint8_t *proxy;
  uint8_t *ent;
  int stays;

  if (!body) return;
  proxy = *(uint8_t **)(body + 0xc8);
  if (!proxy) return;
  ent = *(uint8_t **)(comp + 0x18);
  /* Exact MSVC stays_in_world check verified @ 0x099f09..0x099f35:
     (comp+FL_PH_WAKE_COUNT != 0 || ent[0x1c4] == 0 || comp[FL_PH_KEEP_ON_SLEEP] != 0) && ent->parent (+0xa0) == NULL */
  stays = (ent &&
           (*(const uint16_t *)(comp + FL_PH_WAKE_COUNT) != 0u ||
            ent[0x1c4] == 0u ||
            comp[FL_PH_KEEP_ON_SLEEP] != 0u) &&
           *(void *const *)(ent + 0xa0) == NULL) ? 1 : 0;

  if (sj_srv_phys_update_proxy_inplace(comp, body, proxy, stays))
    return;

  ((phys_world_fn)(g_srv_base + g_srv_rvas->bullet.phys_rem_from_world))(comp);
  if (stays)
    ((phys_world_fn)(g_srv_base + g_srv_rvas->bullet.phys_add_to_world))(comp);
}

static void sj_srv_phys_cpp_set_cmask_hook(void *comp_ptr, uint16_t mask)
{
  uint8_t *comp = (uint8_t *)comp_ptr;
  if (*(const uint16_t *)(comp + FL_PH_MASK) == mask)
    return;
  *(uint16_t *)(comp + FL_PH_NET_DIRTY) |= 4u;
  *(uint16_t *)(comp + FL_PH_MASK) = mask;
  sj_srv_phys_apply_filter_change(comp);
}

static void sj_srv_phys_cpp_set_collides_hook(void *comp_ptr, uint16_t mask)
{
  uint8_t *comp = (uint8_t *)comp_ptr;
  if (*(const uint16_t *)(comp + FL_PH_COLLIDES) == mask)
    return;
  *(uint16_t *)(comp + FL_PH_COLLIDES) = mask;
  sj_srv_phys_apply_filter_change(comp);
}

static void sj_srv_phys_cpp_set_cgroup_hook(void *comp_ptr, uint16_t grp)
{
  uint8_t *comp = (uint8_t *)comp_ptr;
  if (*(const uint16_t *)(comp + FL_PH_GROUP) == grp)
    return;
  *(uint16_t *)(comp + FL_PH_NET_DIRTY) |= 8u;
  *(uint16_t *)(comp + FL_PH_GROUP) = grp;
  sj_srv_phys_apply_filter_change(comp);
}

static int sj_srv_install_opt21_phys_mask_inplace(void)
{
  static const uint8_t sig_cm_srv[16] = {
#if FL_GAME_BUILD == 765779
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0xd9, 0x66,0x39,0x91,0xac,0x00,0x00,0x00
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x66, 0x39, 0x91, 0xec, 0x00, 0x00, 0x00
#endif
  };
  static const uint8_t sig_cm_cli[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x57, 0x48,0x83,0xec,0x20, 0x0f,0xb7,0xfa, 0x48,0x8b,0xd9
  };
  static const uint8_t sig_co[16] = {
#if FL_GAME_BUILD == 765779
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0xd9, 0x66,0x39,0x91,0xae,0x00,0x00,0x00
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x66, 0x39, 0x91, 0xee, 0x00, 0x00, 0x00
#endif
  };
  static const uint8_t sig_cg_srv[16] = {
#if FL_GAME_BUILD == 765779
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0xd9, 0x66,0x39,0x91,0xb0,0x00,0x00,0x00
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x66, 0x39, 0x91, 0xf0, 0x00, 0x00, 0x00
#endif
  };
  static const uint8_t sig_cg_cli[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x57, 0x48,0x83,0xec,0x20, 0x0f,0xb7,0xfa, 0x48,0x8b,0xd9
  };
  static const uint8_t sig_add[16] = {
#if FL_GAME_BUILD == 765779
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0x51,0x78, 0x48,0x8b,0xd9, 0x48,0x85,0xd2
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0x91, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_rem[16] = {
#if FL_GAME_BUILD == 765779
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0x41,0x78, 0x48,0x8b,0xd9, 0x48,0x85,0xc0
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0x81, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  const uint8_t *sig_cm = g_srv_rvas->is_client ? sig_cm_cli : sig_cm_srv;
  const uint8_t *sig_cg = g_srv_rvas->is_client ? sig_cg_cli : sig_cg_srv;
  size_t len_cm = g_srv_rvas->is_client ? 10u : 9u;
  size_t len_cg = g_srv_rvas->is_client ? 10u : 9u;
  uintptr_t o1 = 0, o2 = 0, o3 = 0;
  int n = 0;

  if (!sj_srv_verify_bytes(g_srv_rvas->bullet.phys_add_to_world, sig_add, sizeof(sig_add), "cPhys::AddToWorld") ||
      !sj_srv_verify_bytes(g_srv_rvas->bullet.phys_rem_from_world, sig_rem, sizeof(sig_rem), "cPhys::RemoveFromWorld"))
    return 0;

  if (sj_srv_install_detour(g_srv_rvas->bullet.phys_set_cmask_cpp, sig_cm, 16, len_cm,
                            (uintptr_t)sj_srv_phys_cpp_set_cmask_hook, &o1,
                            "cPhys::SetCollisionMask"))
    n++;
  if (sj_srv_install_detour(g_srv_rvas->bullet.phys_set_collides_cpp, sig_co, sizeof(sig_co), 9,
                            (uintptr_t)sj_srv_phys_cpp_set_collides_hook, &o2,
                            "cPhys::SetCollidesMask"))
    n++;
  if (sj_srv_install_detour(g_srv_rvas->bullet.phys_set_cgroup_cpp, sig_cg, 16, len_cg,
                            (uintptr_t)sj_srv_phys_cpp_set_cgroup_hook, &o3,
                            "cPhys::SetCollisionGroup"))
    n++;
  return n;
}

/* =========================================================================
** Opt 22: Bullet SynchronizeMotionStates Fast (bt-sync-motion-fast,
**         R29B Opt 72A-4) — stationary-body skip + inline translation-only
**         4x4 affine local/world/inverse matrix update for root rigid bodies.
** ========================================================================= */

SJ_SRV_API int sj_srv_bt_sync_motion_can_skip_pos(float px, float py, float pz,
                                                  const float tr_lpos[3],
                                                  const float tr_wpos[3],
                                                  uint16_t dirty_flags,
                                                  const void *parent,
                                                  const void *plat_beg,
                                                  const void *plat_end)
{
  uint32_t ux, uy, uz, lx, ly, lz, wx, wy, wz;
  if (!tr_lpos || !tr_wpos || dirty_flags != 0u || parent != NULL || plat_beg != plat_end)
    return 0;
  memcpy(&ux, &px, 4); memcpy(&uy, &py, 4); memcpy(&uz, &pz, 4);
  memcpy(&lx, &tr_lpos[0], 4); memcpy(&ly, &tr_lpos[1], 4); memcpy(&lz, &tr_lpos[2], 4);
  memcpy(&wx, &tr_wpos[0], 4); memcpy(&wy, &tr_wpos[1], 4); memcpy(&wz, &tr_wpos[2], 4);
  return (ux == lx && uy == ly && uz == lz &&
          ux == wx && uy == wy && uz == wz) ? 1 : 0;
}

SJ_SRV_API int sj_srv_bt_transform_translate_only(uint8_t *tr, const float pos[3],
                                                  float out_old_wpos[3])
{
  float px, py, pz;
  float *lmat, *imat, *wmat, *iwmat;
  uint16_t flags;
  float ix, iy, iz;

  if (!tr || !pos || !out_old_wpos)
    return 0;
  px = pos[0]; py = pos[1]; pz = pos[2];
  if (!isfinite(px) || !isfinite(py) || !isfinite(pz))
    return 0;

  lmat  = (float *)(tr + 0x90);
  imat  = (float *)(tr + 0xd0);
  wmat  = (float *)(tr + 0x110);
  iwmat = (float *)(tr + 0x150);

  if (lmat[12] != 0.0f || lmat[13] != 0.0f || lmat[14] != 0.0f || lmat[15] != 1.0f ||
      imat[12] != 0.0f || imat[13] != 0.0f || imat[14] != 0.0f || imat[15] != 1.0f)
    return 0;

  /* Exact match to cTransformComponent::SetPosition_inner (0x0896b0..0x089722). */
  flags = *(const uint16_t *)(tr + 0x1ba);
  if (px != *(const float *)(tr + 0x38)) flags |= 0x02u;
  if (py != *(const float *)(tr + 0x3c)) flags |= 0x04u;
  if (pz != *(const float *)(tr + 0x40)) flags |= 0x08u;
  if ((flags & 0x0eu) != 0u) flags |= 0x01u;
  *(uint16_t *)(tr + 0x1ba) = flags;

  out_old_wpos[0] = *(const float *)(tr + 0x50);
  out_old_wpos[1] = *(const float *)(tr + 0x54);
  out_old_wpos[2] = *(const float *)(tr + 0x58);

  *(float *)(tr + 0x38) = px;
  *(float *)(tr + 0x3c) = py;
  *(float *)(tr + 0x40) = pz;
  *(float *)(tr + 0x50) = px;
  *(float *)(tr + 0x54) = py;
  *(float *)(tr + 0x58) = pz;

  /* Row-major M_local (+0x90): translation stored at [3, 7, 11] (verified @ 0x088eda). */
  lmat[3]  = px;
  lmat[7]  = py;
  lmat[11] = pz;
  memcpy(wmat, lmat, 64u);

  /* M_inv_local (+0xd0): -A^-1 * pos stored at [3, 7, 11], copied to M_inv_world (+0x150). */
  ix = -(imat[0] * px + imat[1] * py + imat[2]  * pz);
  iy = -(imat[4] * px + imat[5] * py + imat[6]  * pz);
  iz = -(imat[8] * px + imat[9] * py + imat[10] * pz);
  imat[3]  = ix;
  imat[7]  = iy;
  imat[11] = iz;
  memcpy(iwmat, imat, 64u);
  return 1;
}

static inline void sj_srv_bt_sync_setpos_fast(uint8_t *tr, uint8_t *ent,
                                              const float pos[3],
                                              void (*set_pos)(void *, const float[3]))
{
  typedef void (*tr_listener_fn)(void *listener, const float *mat);
  typedef void (*em_upd_pos_fn)(void *em, void *ent, const float *old_pos, const float *new_pos);

  if (ent &&
      *(void *const *)(ent + 0xa0) == NULL && /* no parent */
      (*(void *const *)(ent + 0x88) == *(void *const *)(ent + 0x90) ||
       sj_srv_ent_children_all_classified(ent)) && /* Opt 25: classified-child passthrough */
      *(void *const *)(ent + 0xb0) == *(void *const *)(ent + 0xb8) && /* no platform children */
      *(void *const *)(ent + 0xd8) == *(void *const *)(ent + 0xe0) && /* no followers */
      *(void *const *)(ent + 0x1f0) == (void *)(tr + 0x20)) { /* standard pos provider */
    uint8_t *sim = *(uint8_t **)(ent + 0xf0);
    uint8_t *em = sim ? *(uint8_t **)(sim + 0x78) : NULL;
    float old_wpos[3];
    if (em && sj_srv_bt_transform_translate_only(tr, pos, old_wpos)) {
      void *listener = *(void **)(ent + 0x118);
      /* Exact match to 0x0ffcd0 (UpdateCachedPos) + 0x10c400 (MarkSleepDirty). */
      *(float *)(ent + 0x200) = pos[0];
      *(float *)(ent + 0x204) = pos[1];
      *(float *)(ent + 0x208) = pos[2];
      FlGridPoint grid=fl_note_move(old_wpos[0],old_wpos[2],pos[0],pos[2],g_srv_fe_last_cell_sz);
      em[0x269] = 1u;
      const uint8_t *em_entry=(const uint8_t *)(g_srv_base+g_srv_rvas->spatial.em_upd_ent_pos);
      if (!listener && fl_em_is_ours(em_entry)) {
        ++fl_motion_joined;
        fl_em_position(em,ent,old_wpos,(const float *)(tr+0x50),1,grid);
        return;
      }
      if (listener)
        ((tr_listener_fn)(g_srv_base + g_srv_rvas->bullet.tr_set_listener))(listener, (const float *)(tr + 0x90));
      ((em_upd_pos_fn)(g_srv_base + g_srv_rvas->spatial.em_upd_ent_pos))(em, ent, old_wpos, (const float *)(tr + 0x50));
      return;
    }
  }
  set_pos(tr, pos);
}

static void sj_srv_bt_sync_motion_states_hook(void *world)
{
  typedef void (*sync_single_fn)(void *world, void *body);
  typedef void (*tr_setpos_fn)(void *tr, const float pos[3]);
  uint8_t *w = (uint8_t *)world;
  void *motion_vtbl = (void *)(g_srv_base + g_srv_rvas->bullet.phys_motion_vtbl);
  uint8_t threaded = *(const uint8_t *)(g_srv_base + g_srv_rvas->bullet.phys_threaded_flag);
  sync_single_fn sync_single = (sync_single_fn)(g_srv_base + g_srv_rvas->bullet.sync_single_motion);
  tr_setpos_fn set_pos = (tr_setpos_fn)(g_srv_base + g_srv_rvas->bullet.tr_setpos_inner);
  float local_time = *(const float *)(w + 0x170);
  int lat_comp = (w[0x1a4] != 0u);
  float fts = *(const float *)(w + 0x174);
  int use_base_dt = (lat_comp && fts != 0.0f);
  float base_dt = use_base_dt ? (local_time - fts) : local_time;

  if (w[0x17a] != 0u) {
    int n = *(const int32_t *)(w + 0x0c);
    int i;
    for (i = 0; i < n; i++) {
      uint8_t **arr = *(uint8_t ***)(w + 0x18);
      uint8_t *body = arr[i];
      uint8_t *ms;
      if (i + 2 < n)
        __builtin_prefetch(arr[i + 2], 0, 1);
      if ((body[0x108] & 0x02u) == 0u) continue;
      ms = *(uint8_t **)(body + 0x218);
      if (!ms || (body[0xe8] & 0x03u) != 0u) continue;
      if (!threaded && *(void **)ms == motion_vtbl) {
        uint8_t *tr = *(uint8_t **)(ms + 0x08);
        if (tr) {
          float dt = use_base_dt ? base_dt : (local_time * *(const float *)(body + 0x118));
          float pos[3];
          uint8_t *ent = *(uint8_t **)(tr + 0x18);
          /* Win64 MSVC btRigidBody: interpOrigin=+0x80, interpLinVel=+0x90 (verified @ 0x37618b). */
          pos[0] = *(const float *)(body + 0x80) + dt * *(const float *)(body + 0x90);
          pos[1] = *(const float *)(body + 0x84) + dt * *(const float *)(body + 0x94);
          pos[2] = *(const float *)(body + 0x88) + dt * *(const float *)(body + 0x98);
          if (ent && sj_srv_bt_sync_motion_can_skip_pos(
                  pos[0], pos[1], pos[2],
                  (const float *)(tr + 0x38), (const float *)(tr + 0x50),
                  *(const uint16_t *)(tr + 0x1ba),
                  *(void *const *)(ent + 0xa0),
                  *(void *const *)(ent + 0xb0),
                  *(void *const *)(ent + 0xb8)))
            continue;
          sj_srv_bt_sync_setpos_fast(tr, ent, pos, set_pos);
        }
      } else {
        sync_single(world, body);
      }
      n = *(const int32_t *)(w + 0x0c);
    }
  } else {
    int n = *(const int32_t *)(w + 0x144);
    int i;
    for (i = 0; i < n; i++) {
      uint8_t **arr = *(uint8_t ***)(w + 0x150);
      uint8_t *body = arr[i];
      int32_t act = *(const int32_t *)(body + 0xf4);
      uint8_t *ms;
      if (i + 2 < n)
        __builtin_prefetch(arr[i + 2], 0, 1);
      if (act == 2 || act == 5) continue;
      ms = *(uint8_t **)(body + 0x218);
      if (!ms || (body[0xe8] & 0x03u) != 0u) continue;
      if (!threaded && *(void **)ms == motion_vtbl) {
        uint8_t *tr = *(uint8_t **)(ms + 0x08);
        if (tr) {
          float dt = use_base_dt ? base_dt : (local_time * *(const float *)(body + 0x118));
          float pos[3];
          uint8_t *ent = *(uint8_t **)(tr + 0x18);
          pos[0] = *(const float *)(body + 0x80) + dt * *(const float *)(body + 0x90);
          pos[1] = *(const float *)(body + 0x84) + dt * *(const float *)(body + 0x94);
          pos[2] = *(const float *)(body + 0x88) + dt * *(const float *)(body + 0x98);
          if (ent && sj_srv_bt_sync_motion_can_skip_pos(
                  pos[0], pos[1], pos[2],
                  (const float *)(tr + 0x38), (const float *)(tr + 0x50),
                  *(const uint16_t *)(tr + 0x1ba),
                  *(void *const *)(ent + 0xa0),
                  *(void *const *)(ent + 0xb0),
                  *(void *const *)(ent + 0xb8)))
            continue;
          sj_srv_bt_sync_setpos_fast(tr, ent, pos, set_pos);
        }
      } else {
        sync_single(world, body);
      }
      n = *(const int32_t *)(w + 0x144);
    }
  }
}

static int sj_srv_install_opt22_bt_sync_motion(void)
{
  static const uint8_t sig_sms[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x74,0x24,0x10,
    0x57, 0x48,0x83,0xec,0x20, 0x33
  };
  static const uint8_t sig_ssm[16] = {
    0x40,0x53, 0x48,0x83,0xec,0x70, 0x48,0x83,0xba,0x18,0x02,0x00,0x00,0x00, 0x48,0x8b
  };
  static const uint8_t sig_pos[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x57, 0x48,0x83,0xec,0x30,
    0xf3,0x0f,0x10,0x41,0x38, 0x33
  };
  static const uint8_t sig_lst[12] = {
    0x8b,0x02, 0x89,0x41,0x0c, 0x8b,0x42,0x04, 0x89,0x41,0x10, 0x8b
  };
  uintptr_t orig = 0;

  if (!sj_srv_verify_vtable_slot(g_srv_rvas->bullet.ddw_vtable, 7, g_srv_rvas->bullet.sync_motion_states, "btDDW::syncMotionStates_vt") ||
      !sj_srv_verify_bytes(g_srv_rvas->bullet.sync_single_motion, sig_ssm, sizeof(sig_ssm), "btDDW::syncSingleMotion") ||
      !sj_srv_verify_bytes(g_srv_rvas->bullet.tr_setpos_inner, sig_pos, sizeof(sig_pos), "cTransform::SetPos_inner") ||
      !sj_srv_verify_bytes(g_srv_rvas->bullet.tr_set_listener, sig_lst, sizeof(sig_lst), "cTransform::SetListener"))
    return 0;

  return sj_srv_install_detour(g_srv_rvas->bullet.sync_motion_states, sig_sms, sizeof(sig_sms), 15,
                               (uintptr_t)sj_srv_bt_sync_motion_states_hook, &orig,
                               "btDDW::synchronizeMotionStates");
}

/* =========================================================================
** Opt 23: ReplicaManager3::SetVisibilityMask Fast (rm3-vismask-fast,
**         R29B Opt 72B-2) — ctzll bit iteration + empty OrderedList elision.
** ========================================================================= */

SJ_SRV_API int sj_srv_rm3_vismask_plan(uint64_t new_mask, uint64_t changed_bits,
                                       const uint32_t slot_sizes[64],
                                       int *out_removes, int *out_inserts,
                                       int *out_skipped_empty)
{
  uint64_t rem = changed_bits;
  int removes = 0, inserts = 0, skipped = 0;
  while (rem != 0ULL) {
    int b = __builtin_ctzll(rem);
    uint64_t bit = 1ULL << b;
    rem &= rem - 1ULL;
    if ((new_mask & bit) != 0ULL) {
      if (slot_sizes && slot_sizes[b] == 0u)
        skipped++;
      else
        removes++;
    } else {
      inserts++;
    }
  }
  if (out_removes)       *out_removes = removes;
  if (out_inserts)       *out_inserts = inserts;
  if (out_skipped_empty) *out_skipped_empty = skipped;
  return removes + inserts;
}

typedef void (*srv_rm3_set_vismask_fn)(void *rm_ptr, void *replica,
                                       uint64_t new_mask, uint64_t changed_bits);
typedef void (*srv_rm3_remove_all_maps_fn)(void *rm_ptr, void *replica);
static srv_rm3_set_vismask_fn     g_srv_orig_rm3_set_vismask = NULL;
static srv_rm3_remove_all_maps_fn g_srv_orig_rm3_remove_all_maps = NULL;

static void sj_srv_rm3_set_vismask_hook(void *rm_ptr, void *replica,
                                        uint64_t new_mask, uint64_t changed_bits)
{
  typedef uint8_t (*vis_rem_fn)(void *list, void **rep_ptr);
  typedef void (*vis_ins_fn)(void *list, void **rep_ptr, void **rep_ptr2);
  uint8_t *rm = (uint8_t *)rm_ptr;
  uint8_t *rep = (uint8_t *)replica;
  vis_rem_fn rem_fn;
  vis_ins_fn ins_fn;
  uint64_t rem;
  void *rep_local;

  /* Unified Client Opt 2 / Server Opt 23 dispatch:
     On pure client (when ClientVis is enabled), short-circuit dead OrderedList
     writes unless draining stale host entries after a host -> client transition. */
  if (g_srv_rvas->is_client) {
    if (g_srv_client_vis_opt_enabled && sj_srv_is_pure_client()) {
      if (g_srv_opt2_host_dirty) {
        if (sj_srv_opt2_rm_has_any_entries(rm_ptr)) {
          g_srv_orig_rm3_set_vismask(rm_ptr, replica, new_mask, changed_bits);
          return;
        }
        g_srv_opt2_host_dirty = 0;
      }
      *(uint64_t *)(rep + 0x190) = new_mask;
      return;
    }
    g_srv_opt2_host_dirty = 1;
    if (!g_srv_rm3_vismask_opt_enabled) {
      g_srv_orig_rm3_set_vismask(rm_ptr, replica, new_mask, changed_bits);
      return;
    }
  }

  rem_fn = (vis_rem_fn)(g_srv_base + g_srv_rvas->rm3.vis_remove);
  ins_fn = (vis_ins_fn)(g_srv_base + g_srv_rvas->rm3.vis_insert);
  rem = changed_bits;
  rep_local = replica;

  *(uint64_t *)(rep + 0x190) = new_mask;
  while (rem != 0ULL) {
    int b = __builtin_ctzll(rem);
    uint64_t bit = 1ULL << b;
    uint8_t *slot = rm + 0x8a8u + (size_t)b * 0x28u;
    rem &= rem - 1ULL;
    if ((new_mask & bit) != 0ULL) {
      if (*(const uint32_t *)(slot + 0x08) != 0u)
        (void)rem_fn(slot, &rep_local);
    } else {
      ins_fn(slot, &rep_local, &rep_local);
    }
  }
}

static void sj_srv_rm3_remove_all_maps_hook(void *rm_ptr, void *replica)
{
  if (g_srv_client_vis_opt_enabled && sj_srv_is_pure_client()) {
    if (g_srv_opt2_host_dirty) {
      if (sj_srv_opt2_rm_has_any_entries(rm_ptr)) {
        g_srv_orig_rm3_remove_all_maps(rm_ptr, replica);
        return;
      }
      g_srv_opt2_host_dirty = 0;
    }
    return;
  }
  g_srv_opt2_host_dirty = 1;
  g_srv_orig_rm3_remove_all_maps(rm_ptr, replica);
}

static int sj_srv_install_opt23_rm3_vismask(int want_rm3_vismask,
                                            int want_client_vis,
                                            int *out_vismask,
                                            int *out_clivis)
{
  static const uint8_t sig_vm[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x6c,0x24,0x18,
    0x48,0x89,0x74,0x24,0x20, 0x57
  };
  static const uint8_t sig_rm_maps[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x54,0x24,0x10,
    0x57, 0x48,0x83,0xec,0x20, 0x48
  };
  static const uint8_t sig_rem[12] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x74,0x24,0x10, 0x48,0x89
  };
  static const uint8_t sig_ins[12] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x6c,0x24,0x10, 0x48,0x89
  };
  uintptr_t orig_vm = 0, orig_rm = 0;
  int vis_ready = 0, clivis_ready = 0;
  int vm_ok = 0, rm_ok = 0;

  if (want_rm3_vismask &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.vis_remove, sig_rem, sizeof(sig_rem), "RM3::VisRemove") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.vis_insert, sig_ins, sizeof(sig_ins), "RM3::VisInsert")) {
    vis_ready = 1;
  }
  if (want_client_vis && g_srv_rvas->is_client && g_srv_rvas->rm3.remove_all_maps &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.remove_all_maps, sig_rm_maps, sizeof(sig_rm_maps),
                          "RemoveReplicaFromAllMaps")) {
    clivis_ready = 1;
  }

  if (vis_ready || clivis_ready) {
    if (sj_srv_install_detour(g_srv_rvas->rm3.set_vismask, sig_vm, sizeof(sig_vm), 15,
                              (uintptr_t)sj_srv_rm3_set_vismask_hook, &orig_vm,
                              "RM3::SetVisibilityMask")) {
      g_srv_orig_rm3_set_vismask = (srv_rm3_set_vismask_fn)orig_vm;
      vm_ok = 1;
    }
  }
  if (vm_ok && clivis_ready) {
    if (sj_srv_install_detour(g_srv_rvas->rm3.remove_all_maps, sig_rm_maps, sizeof(sig_rm_maps), 10,
                              (uintptr_t)sj_srv_rm3_remove_all_maps_hook, &orig_rm,
                              "RemoveReplicaFromAllMaps")) {
      g_srv_orig_rm3_remove_all_maps = (srv_rm3_remove_all_maps_fn)orig_rm;
      rm_ok = 1;
    }
  }

  g_srv_rm3_vismask_opt_enabled = (vm_ok && vis_ready) ? 1 : 0;
  g_srv_client_vis_opt_enabled  = (vm_ok && rm_ok) ? 1 : 0;
  if (out_vismask) *out_vismask = g_srv_rm3_vismask_opt_enabled;
  if (out_clivis)  *out_clivis  = g_srv_client_vis_opt_enabled;
  return (g_srv_rm3_vismask_opt_enabled || g_srv_client_vis_opt_enabled);
}

/* =========================================================================
** Opt 26 (Opt 74D-2): Mutation-Safe Epoch Invalidation Hooks for FindEntities v5
**                     64-Slot Packed Cell Snapshot Cache
** ========================================================================= */
typedef void (*srv_tagset_mut_fn)(void *ts, const void *hs);
typedef void (*srv_ent_ucp_fn)(void *ent);
typedef void (*srv_em_flush_fn)(void *em);

static srv_tagset_mut_fn g_srv_orig_ts_add_w7 = NULL;
static srv_tagset_mut_fn g_srv_orig_ts_rem_w7 = NULL;
static srv_ent_ucp_fn    g_srv_orig_ent_ucp_w7 = NULL;
static srv_em_flush_fn   g_srv_orig_em_flush_w7 = NULL;

static void sj_srv_ts_add_hook_w7(void *ts, const void *hs)
{
  uint32_t old_cnt = ts ? *(const uint32_t *)((const uint8_t *)ts + 0x40) : 0u;
  g_srv_orig_ts_add_w7(ts, hs);
  if (ts && *(const uint32_t *)((const uint8_t *)ts + 0x40) != old_cnt) {
    /* Opt 29 (Opt 75B-1): Monotonic bloom OR instead of global epoch bump! */
    if (hs) {
      sj_srv_fe_on_add_tag(*(const uint32_t *)hs);
    } else {
      g_srv_fe_cell_epoch++;
      g_srv_fe_added_bloom = 0ULL;
    }
  }
}

static void sj_srv_ts_rem_hook_w7(void *ts, const void *hs)
{
  /* Opt 29 (Opt 75B-1): RemoveTag NEVER bumps cell_epoch (bloom stays superset). */
  g_srv_orig_ts_rem_w7(ts, hs);
  sj_srv_fe_on_remove_tag();
}

static void sj_srv_ent_ucp_hook_w7(void *ent_ptr)
{
  const uint8_t *e = (const uint8_t *)ent_ptr;
  float ox = e ? *(const float *)(e + 0x200) : 0.0f;
  float oy = e ? *(const float *)(e + 0x204) : 0.0f;
  float oz = e ? *(const float *)(e + 0x208) : 0.0f;
  g_srv_orig_ent_ucp_w7(ent_ptr);
  if (e) {
    float nx = *(const float *)(e + 0x200);
    float ny = *(const float *)(e + 0x204);
    float nz = *(const float *)(e + 0x208);
    if (nx != ox || ny != oy || nz != oz)
      sj_srv_fe_on_pos_change(ox, oz, nx, nz, g_srv_fe_last_cell_sz);
  }
}

static void sj_srv_em_flush_hook_w7(void *em)
{
  g_srv_fe_cell_epoch++;
  g_srv_fe_added_bloom = 0ULL;
  g_srv_orig_em_flush_w7(em);
  g_srv_fe_cell_epoch++;
  g_srv_fe_added_bloom = 0ULL;
}

static int sj_srv_install_opt26_fe_v5(void)
{
  static const uint8_t sig_add_srv[16] = {
    0x48,0x89,0x5c,0x24,0x10, 0x48,0x89,0x6c,0x24,0x18,
    0x57, 0x41,0x54, 0x41,0x55, 0x48
  };
  static const uint8_t sig_add_cli[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x6c,0x24,0x10,
    0x48,0x89,0x74,0x24,0x18, 0x57
  };
  const uint8_t *sig_add = g_srv_rvas->is_client ? sig_add_cli : sig_add_srv;
  static const uint8_t sig_rem[16] = {
    0x4c,0x8b,0x41,0x30, 0x8b,0x41,0x40, 0x44,0x8b,0x12,
    0x4d,0x8d,0x0c,0x80, 0x4c,0x8b
  };
  static const uint8_t sig_ucp[16] = {
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0xd9,
    0x48,0x8b,0x89,0xf0,0x01,0x00,0x00
  };
  static const uint8_t sig_fl[16] = {
    0x40,0x56, 0x48,0x83,0xec,0x50, 0x48,0x8b,0xf1,
    0x4c,0x8d,0x05,0x00,0x00,0x00,0x00
  };
  static const uint8_t mask_fl[16] = {
    0xff,0xff, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,
    0xff,0xff,0xff,0x00,0x00,0x00,0x00
  };
  uintptr_t o_add = 0, o_rem = 0, o_ucp = 0, o_fl = 0;
  int n = 0;

  if (sj_srv_install_detour(g_srv_rvas->spatial.tagset_add_tag, sig_add, 16, 10,
                            (uintptr_t)sj_srv_ts_add_hook_w7, &o_add,
                            "cTagSet::AddTag_inval")) {
    g_srv_orig_ts_add_w7 = (srv_tagset_mut_fn)o_add;
    n++;
  }
  if (sj_srv_install_detour(g_srv_rvas->spatial.tagset_rem_tag, sig_rem, sizeof(sig_rem), 10,
                            (uintptr_t)sj_srv_ts_rem_hook_w7, &o_rem,
                            "cTagSet::RemoveTag_inval")) {
    g_srv_orig_ts_rem_w7 = (srv_tagset_mut_fn)o_rem;
    n++;
  }
  if (sj_srv_install_detour(g_srv_rvas->spatial.ent_upd_cached_pos, sig_ucp, sizeof(sig_ucp), 9,
                            (uintptr_t)sj_srv_ent_ucp_hook_w7, &o_ucp,
                            "cEnt::UpdateCachedPos_inval")) {
    g_srv_orig_ent_ucp_w7 = (srv_ent_ucp_fn)o_ucp;
    n++;
  }
  if (sj_srv_install_detour_masked(g_srv_rvas->core.em_flush_pending, sig_fl, mask_fl,
                                   sizeof(sig_fl), 9,
                                   (uintptr_t)sj_srv_em_flush_hook_w7, &o_fl,
                                   "cEM::FlushPending_inval")) {
    g_srv_orig_em_flush_w7 = (srv_em_flush_fn)o_fl;
    n++;
  }
  if (n == 4 && g_srv_orig_sh_upd_pos && g_srv_orig_em_upd_pos)
    g_srv_fe_inval_hooks_ok = 1;
  return n;
}

/* =========================================================================
** Client Coordination Helpers & Unified Dual-Profile Initialization
** ========================================================================= */

static void sj_dst_opt_win64_server_set_sim_gc_cb(sj_dst_opt_sim_gc_cb_fn cb)
{
  g_srv_sim_gc_client_cb = cb;
}

static void sj_dst_opt_win64_server_on_rm3_dtor(void)
{
  g_srv_opt2_host_dirty = 0;
  sj_srv_rm3_preser_on_reset();
}

static int sj_dst_opt_win64_server_rm3_deref_hooks_active(void)
{
  return g_srv_opt31_deref_hooked;
}

