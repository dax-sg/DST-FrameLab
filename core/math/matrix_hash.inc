#if !LJ_HASGCARENA
#include "matrix.inc"
#endif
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
#if FL_ROLE_CLIENT
  uint8_t  plain; /* Set only after exact text validation, cleared on replacement. */
  uint8_t  pad[2];
#else
  uint8_t  pad[3];
#endif /* FL_ROLE_CLIENT */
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
#if FL_ROLE_CLIENT
      sl->plain = 0;
#endif /* FL_ROLE_CLIENT */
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

#if FL_ROLE_CLIENT
#include "../../client/src/client_tag.inc"
static inline uint32_t sj_srv_gcstr_klei_hash(const GCstr *gs)
{
  if (!gs) return 0u;
  return sj_srv_gcstr_klei_hash_raw(gs->hash, strdata(gs), gs->len, NULL);
#else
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
#endif /* FL_ROLE_CLIENT */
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

