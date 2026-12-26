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

#if FL_ROLE_CLIENT
SJ_SRV_API int sj_srv_em_update_pos_can_fast(const uint8_t *ent,
                                             uint8_t em_wake_enabled,
                                             float dx, float dy, float dz)
{
  const SjMsvcTagSet *ts;
  if (!ent)
    return 0;
  /* MSVC cEntity: platform children (+0xb0/+0xb8), children (+0x88/+0x90). */
  if (*(const void *const *)(ent + 0xb0) != *(const void *const *)(ent + 0xb8))
    return 0;
  if (*(const void *const *)(ent + 0x88) != *(const void *const *)(ent + 0x90) &&
      !sj_srv_ent_children_all_classified(ent))
    return 0;
#else
/* When synchronizing directly from Bullet the same child checks were
 * performed immediately before translation, without a host callback. */
static inline int fl_em_move_rules(const uint8_t *ent,uint8_t em_wake_enabled,
                                   float dx,float dy,float dz) {
  const SjMsvcTagSet *ts;
#endif /* FL_ROLE_CLIENT */
  /* MSVC map/ocean node (+0x1e8) & inactive byte (+0x1c4). */
  if (*(const void *const *)(ent + 0x1e8) != NULL && ent[0x1c4] == 0u)
    return 0;
  if (em_wake_enabled != 0u) {
    float dist_sq = dx * dx + dy * dy + dz * dz;
    if (!(dist_sq <= 1.0f))
      return 0;
  }
#if FL_EM_DEFERRED
  else {
    /* The stock update also enqueues far moves while sleeping is disabled. */
    const float distance = dx * dx + dy * dy + dz * dz;
    if (!(distance <= 16000000000.0f)) return 0;
  }
#endif
  ts = (const SjMsvcTagSet *)(ent + 0x150);
  if (ts->count > 0u) {
    if (!ts->data || sj_srv_tagset_has_tag(ts->data, ts->count, SRV_TAG_HASH_PLATFORM_WALK))
      return 0;
  }
  return 1;
#if !FL_ROLE_CLIENT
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
#endif /* FL_ROLE_CLIENT */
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

#if FL_ROLE_CLIENT
static void sj_srv_sh_update_ent_pos_hook(void *sh_ptr, void *ent, const float *xz)
{
  const uint8_t *sh = (const uint8_t *)sh_ptr;
  float cell_sz;
  int32_t cx, cz;
  const uint8_t *head, *node, *lb;

  if (!sh || !ent || !xz) {
    g_srv_orig_sh_upd_pos(sh_ptr, ent, xz);
    return;
  }
  cell_sz = *(const float *)(sh + 0x38);
  cx = (int32_t)floorf(xz[0] / cell_sz);
  cz = (int32_t)floorf(xz[1] / cell_sz);

  /* MSVC std::map<cEntity*, pair<int,int>> lookup at sh+0x28 (_Tree head). */
  head = *(const uint8_t *const *)(sh + 0x28);
  if (head) {
    lb = head;
    node = *(const uint8_t *const *)(head + 0x08);
    while (node[0x29] == 0u) {
      if (*(const void *const *)(node + 0x18) < ent) {
        node = *(const uint8_t *const *)(node + 0x10);
      } else {
        lb = node;
        node = *(const uint8_t *const *)(node + 0x00);
      }
    }
    if (lb != head && *(const void *const *)(lb + 0x18) == ent) {
      uint64_t packed = *(const uint64_t *)(lb + 0x20);
      if ((int32_t)packed == cx && (int32_t)(packed >> 32) == cz)
        return; /* Same SpatialHash cell -> O(1) instant return! */
#else
/* A second mod may wrap the entity manager after startup. Only join our
 * own still-installed entry, with no position listener between the two
 * stages. Split page entries and unknown owners stay on the normal route. */
static const FlChange *fl_em_site;
static inline int fl_em_is_ours(const uint8_t *entry) {
  return fl_em_site && fl_em_site->address==entry && fl_em_site->length==FL_EM_ENTRY_SIZE &&
         g_srv_orig_em_upd_pos && !memcmp(entry,fl_em_site->after,FL_EM_ENTRY_SIZE);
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
#endif /* FL_ROLE_CLIENT */
    }
  }
  fl_space.epoch++;
  g_srv_orig_sh_upd_pos(sh_ptr, ent, xz);
}

#if FL_ROLE_CLIENT
static void sj_srv_em_update_ent_pos_hook(void *em, void *ent,
                                          const float *old_pos,
                                          const float *new_pos)
#else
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
  ++fl_space.epoch;
  g_srv_orig_sh_upd_pos(sh,ent,xz);
}
static inline void fl_em_position(void *em,void *ent,const float *old_pos,
                                  const float *new_pos,int marked,FlGridPoint grid)
#endif /* FL_ROLE_CLIENT */
{
  static const float k_eps = 1.1920928955078125e-07f; /* FLT_EPSILON */
  uint8_t *m = (uint8_t *)em;
  uint8_t *e = (uint8_t *)ent;
  float dx, dy, dz;

  if (!m || !e || !old_pos || !new_pos) {
    fl_space.epoch++;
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

#if FL_ROLE_CLIENT
  sj_srv_fe_on_pos_change(old_pos[0], old_pos[2], new_pos[0], new_pos[2],
                          fl_space.last_size);
  if (g_srv_orig_sh_upd_pos &&
      sj_srv_em_update_pos_can_fast(e, m[FL_EM_SLEEP], dx, dy, dz)) {
#else
  if (!marked)
    grid=fl_note_move(old_pos[0],old_pos[2],new_pos[0],new_pos[2],fl_space.last_size);
  if (g_srv_orig_sh_upd_pos &&
      (marked ? fl_em_move_rules(e,m[FL_EM_SLEEP],dx,dy,dz) :
                sj_srv_em_update_pos_can_fast(e,m[FL_EM_SLEEP],dx,dy,dz))) {
#endif /* FL_ROLE_CLIENT */
    void *sh = *(void **)(m + FL_EM_GRID);
    if (sh) {
      float xz[2];
      xz[0] = *(const float *)(e + 0x200);
      xz[1] = *(const float *)(e + 0x208);
#if FL_ROLE_CLIENT
      sj_srv_sh_update_ent_pos_hook(sh, ent, xz);
      return;
    }
  }
  g_srv_orig_em_upd_pos(em, ent, old_pos, new_pos);
#else
      if (grid.x!=INT32_MIN && *(const float *)((const uint8_t *)sh+0x38)==fl_space.last_size &&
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
#endif /* FL_ROLE_CLIENT */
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
#if FL_EM_DEFERRED
  static const uint8_t sig_em_pos[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x30, 0x80
  };
#else
  static const uint8_t sig_em_pos[16] = {
    0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83,
    0xec, 0x30, 0x80, 0xba, 0xc9, 0x01, 0x00, 0x00
  };
#endif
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
  if ((fl_context.process.flags&32) && sj_srv_install_detour(g_srv_rvas->spatial.sh_upd_ent_pos, sig_sh_pos, sizeof(sig_sh_pos), 10,
                            (uintptr_t)sj_srv_sh_update_ent_pos_hook, &orig,
                            "SpatialHash::UpdateEntityPosition")) {
    g_srv_orig_sh_upd_pos = (srv_sh_upd_pos_fn)orig;
    orig = 0;
    if (sj_srv_install_detour(g_srv_rvas->spatial.em_upd_ent_pos, sig_em_pos, sizeof(sig_em_pos), FL_EM_ENTRY_SIZE,
                              (uintptr_t)sj_srv_em_update_ent_pos_hook, &orig,
                              "cEntityManager::UpdateEntityPosition")) {
      g_srv_orig_em_upd_pos = (srv_em_upd_pos_fn)orig;
#if !FL_ROLE_CLIENT
      fl_em_site=fl_count>0 ? &fl_plan[fl_count-1] : NULL;
#endif /* FL_ROLE_CLIENT */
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

