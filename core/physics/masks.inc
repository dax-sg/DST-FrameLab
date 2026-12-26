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
#if FL_ABI_ORIGINAL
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
#if FL_ABI_ORIGINAL
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0xd9, 0x66,0x39,0x91,0xae,0x00,0x00,0x00
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x66, 0x39, 0x91, 0xee, 0x00, 0x00, 0x00
#endif
  };
  static const uint8_t sig_cg_srv[16] = {
#if FL_ABI_ORIGINAL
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
#if FL_ABI_ORIGINAL
    0x40,0x53, 0x48,0x83,0xec,0x20, 0x48,0x8b,0x51,0x78, 0x48,0x8b,0xd9, 0x48,0x85,0xd2
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0x91, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_rem[16] = {
#if FL_ABI_ORIGINAL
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

