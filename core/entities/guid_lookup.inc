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

