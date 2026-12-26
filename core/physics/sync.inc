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
#if FL_ROLE_CLIENT
      sj_srv_fe_on_pos_change(old_wpos[0], old_wpos[2], pos[0], pos[2],
                              fl_space.last_size);
      em[FL_EM_DIRTY] = 1u;
#else
      FlGridPoint grid=fl_note_move(old_wpos[0],old_wpos[2],pos[0],pos[2],fl_space.last_size);
      em[FL_EM_DIRTY] = 1u;
      const uint8_t *em_entry=(const uint8_t *)(g_srv_base+g_srv_rvas->spatial.em_upd_ent_pos);
      if (!listener && fl_em_is_ours(em_entry)) {
        ++fl_motion_joined;
        fl_em_position(em,ent,old_wpos,(const float *)(tr+0x50),1,grid);
        return;
      }
#endif /* FL_ROLE_CLIENT */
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

