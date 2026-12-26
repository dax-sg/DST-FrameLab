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

/* Use high product bits rather than a mask of the low bits. The old
 * odd-multiply-and-mask guaranteed a conflict for keys 64 apart.
 * Keep direct reads: a second to fourth probe was costlier on mixed
 * requests. Both storage and lookup still recheck all live identities. */
_Static_assert(SJ_SRV_ANIM_BUILD_CACHE_SZ == (1u << 6), "Build index width");
_Static_assert(SJ_SRV_ANIM_ANIM_CACHE_SZ == (1u << 7), "Anim index width");
static inline uint32_t fl_build_slot(uint32_t hash)
{
  return (hash * 2654435761u) >> (32 - 6);
}
static inline uint32_t fl_anim_slot(uint32_t bank, uint32_t anim)
{
  uint32_t key = bank ^ (anim * 2654435761u);
  return (key * 2246822519u) >> (32 - 7);
}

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
  uint32_t slot = fl_build_slot(hash);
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
  uint32_t slot = fl_build_slot(hash);
  SjSrvBuildCacheSlot *s = &g_srv_build_cache[slot];
  s->mgr = mgr; s->beg = beg; s->end = end; s->hash = hash; s->idx = idx;
}

SJ_SRV_API const SjMsvcAnimEntry *sj_srv_anim_cache_lookup_anim(
    const void *mgr, const SjMsvcBankEntry *beg, const SjMsvcBankEntry *end,
    uint32_t bank_hash, uint32_t anim_hash, int *out_hit)
{
  uint32_t slot = fl_anim_slot(bank_hash, anim_hash);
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
  uint32_t slot = fl_anim_slot(bank_hash, anim_hash);
  SjSrvAnimCacheSlot *s = &g_srv_anim_cache[slot];
  s->mgr = mgr; s->beg = beg; s->end = end;
  s->bank_hash = bank_hash; s->anim_hash = anim_hash;
  s->bank_idx = bank_idx; s->anim_idx = anim_idx;
}

#if FL_ABI_ORIGINAL
typedef void *(*srv_find_build_fn)(void *mgr, const SjMsvcHashedString *hs);
#else
/* 768513 adds a missing-resource diagnostic flag to both entry points.
 * It has no effect on a verified hit. Forward it unchanged on every miss. */
typedef void *(*srv_find_build_fn)(void *mgr, const SjMsvcHashedString *hs, uint8_t report_missing);
#endif
typedef void *(*srv_find_anim_fn)(void *mgr, const SjMsvcHashedString *bank,
#if FL_ABI_ORIGINAL
                                  const SjMsvcHashedString *anim, int32_t facing);
#else
                                  const SjMsvcHashedString *anim, int32_t facing, uint8_t report_missing);
#endif
typedef void *(*srv_get_facing_fn)(const void *bank_anim, int32_t facing);

static srv_find_build_fn g_srv_orig_find_build = NULL;
static srv_find_anim_fn  g_srv_orig_find_anim  = NULL;

/* Keep the binary search and original fallback out of the common
 * hit path. The signature includes the engine diagnostic flag where
 * available. Cache hits continue to read the current resource pointer. */
#if FL_ABI_ORIGINAL
static __attribute__((noinline)) void *fl_build_miss(void *mgr, const SjMsvcHashedString *hs)
#else
static __attribute__((noinline)) void *fl_build_miss(void *mgr, const SjMsvcHashedString *hs, uint8_t report_missing)
#endif
{
  const uint8_t *m = (const uint8_t *)mgr;
  const SjMsvcBuildEntry *beg = *(const SjMsvcBuildEntry *const *)(m + 0xe0);
  const SjMsvcBuildEntry *end = *(const SjMsvcBuildEntry *const *)(m + 0xe8);
  uint32_t hash = hs->hash;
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
#if FL_ABI_ORIGINAL
  return g_srv_orig_find_build(mgr, hs);
#else
  return g_srv_orig_find_build(mgr, hs, report_missing);
#endif
}

#if FL_ABI_ORIGINAL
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
  if (__builtin_expect(hit, 1))
    return res;

#if FL_ABI_ORIGINAL
  return fl_build_miss(mgr, hs);
#else
  return fl_build_miss(mgr, hs, report_missing);
#endif
}

static void *sj_srv_find_anim_fast(void *mgr, const SjMsvcHashedString *bank,
#if FL_ABI_ORIGINAL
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
#if FL_ABI_ORIGINAL
  return g_srv_orig_find_anim(mgr, bank, anim, facing);
#else
  return g_srv_orig_find_anim(mgr, bank, anim, facing, report_missing);
#endif
}

static int sj_srv_install_opt12_anim_cache(int *out_build, int *out_anim)
{
  static const uint8_t sig_fb[16] = {
#if FL_ABI_ORIGINAL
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

