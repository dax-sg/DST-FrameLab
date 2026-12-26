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
      fl_space.epoch++;
      fl_space.added = 0ULL;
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
      sj_srv_fe_on_pos_change(ox, oz, nx, nz, fl_space.last_size);
  }
}

static void sj_srv_em_flush_hook_w7(void *em)
{
  fl_space.epoch++;
  fl_space.added = 0ULL;
  g_srv_orig_em_flush_w7(em);
  fl_space.epoch++;
  fl_space.added = 0ULL;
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

