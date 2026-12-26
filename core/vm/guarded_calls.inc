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
      can fire OnEntityWake/OnEntitySleep when em[FL_EM_SLEEP] != 0, including when can_sleep==0 &&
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
  em_sleep_on       = em ? (em[FL_EM_SLEEP] != 0u) : 1;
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

