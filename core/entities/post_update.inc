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

  m[FL_EM_SLEEP] = 0;
  pool_it = *(void ***)(m + 0xa0);
  if (pool_it == *(void ***)(m + 0xa8)) {
    m[FL_EM_SLEEP] = 1;
    return;
  }

  if (filter) {
    /* Opt 30 (Opt 75B-2): O(K) entity-driven fast path when filter is small. */
    void **fb0 = filter->begin;
    void **fe0 = filter->end;
    size_t fn0 = (fe0 > fb0) ? (size_t)(fe0 - fb0) : 0u;
    if (fn0 == 0u) {
      m[FL_EM_SLEEP] = 1;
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
        m[FL_EM_SLEEP] = 1;
        return;
      }
    }

    sj_srv_pu_build_filter(filter, stack_ht, 256,
                           &ht, &ht_mask, &ht_heap, &has_null,
                           &fbegin, &fend, &fcnt);
    if (fcnt == 0) {
      m[FL_EM_SLEEP] = 1;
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
  m[FL_EM_SLEEP] = 1;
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

