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

