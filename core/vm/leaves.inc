/* =========================================================================
** Opt 10: Win64 Direct-Bridge (35 Verified Zero-Lua-Reentry C++ Leaves)
** ========================================================================= */

#include "../../profiles/proxy.inc"

/* --- Entity leaves (6) --- */
SJ_SRV_API int32_t sj_srv_dir_ent_get_guid(void *proxy, double *out)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (!ent)
    return 0; /* nil */
  out[0] = (double)(*(const uint32_t *)(ent + 0x08));
  return 1;
}

SJ_SRV_API int32_t sj_srv_dir_ent_is_valid(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  return (ent != NULL && ent[0x20c] == 0) ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_dir_ent_is_awake(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  return (ent != NULL && ent[0x1c4] == 0) ? 1 : 0;
}

static int32_t sj_srv_dir_ent_is_visible(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (!ent)
    return -1; /* stock returns 0 values (nil), deopt to preserve */
  return (ent[0x128] != 0) ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_dir_ent_has_tag(void *proxy, uint32_t hash)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  const uint8_t *ts;
  uint32_t cnt;
  const uint32_t *data;
  if (!ent)
    return 0;
  ts = ent + 0x150;
  cnt = *(const uint32_t *)(ts + 0x40);
  if (cnt == 0)
    return 0;
  data = *(const uint32_t *const *)(ts + 0x30);
  return sj_srv_tagset_has_tag(data, cnt, hash);
}

SJ_SRV_API int32_t sj_srv_dir_ent_set_in_limbo(void *proxy, int32_t val)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent)
    ent[0x1c8] = (val != 0) ? 1 : 0;
  return 0;
}

/* --- Transform leaves (5) --- */
static int32_t sj_srv_dir_tr_get_wpos(void *proxy, double *out3)
{
  typedef const float *(*cnode_pos_fn)(void *node);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  void *node;
  void *const *vtbl;
  const float *v;
  if (!comp) return -1;
  node = comp + 0x20;
  vtbl = *(void *const *const *)node;
  v = ((cnode_pos_fn)vtbl[7])(node); /* +0x38: GetWorldPosition */
  out3[0] = (double)v[0];
  out3[1] = (double)v[1];
  out3[2] = (double)v[2];
  return 0;
}

static int32_t sj_srv_dir_tr_get_lpos(void *proxy, double *out3)
{
  typedef const float *(*cnode_pos_fn)(void *node);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  void *node;
  void *const *vtbl;
  const float *v;
  if (!comp) return -1;
  node = comp + 0x20;
  vtbl = *(void *const *const *)node;
  v = ((cnode_pos_fn)vtbl[6])(node); /* +0x30: GetLocalPosition */
  out3[0] = (double)v[0];
  out3[1] = (double)v[1];
  out3[2] = (double)v[2];
  return 0;
}

SJ_SRV_API int32_t sj_srv_dir_tr_get_scale(void *proxy, double *out3)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out3[0] = (double)(*(const float *)(comp + 0x70));
  out3[1] = (double)(*(const float *)(comp + 0x74));
  out3[2] = (double)(*(const float *)(comp + 0x78));
  return 0;
}

static int32_t sj_srv_dir_tr_get_rot(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float deg2rad;
  if (!comp || !out) return -1;
  deg2rad = *(const float *)(g_srv_base + g_srv_rvas->direct.const_deg2rad);
  out[0] = (double)(*(const float *)(comp + 0x88) / deg2rad);
  return 1;
}

/* DST 768513. FollowSymbol may run a Lua callback synchronously. The
   original Luna call owns the reentrant path. Decide before any mutation. */
static inline int fl_transform_has_followers(const uint8_t *ent)
{
  return !ent || *(void *const *)(ent + 0xd8) != *(void *const *)(ent + 0xe0);
}

static int32_t sj_srv_dir_tr_update(void *proxy)
{
  typedef void (*tr_upd_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || fl_transform_has_followers(*(const uint8_t *const *)(comp + 0x18)))
    return -1;
  ((tr_upd_fn)(g_srv_base + g_srv_rvas->direct.fn_tr_update))(comp);
  return 0;
}

/* --- Physics leaves (8) --- */
SJ_SRV_API int32_t sj_srv_dir_phys_get_radius(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + FL_PH_RADIUS));
  return 1;
}

static int32_t sj_srv_dir_phys_get_mass(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + FL_PH_MASS));
  return 1;
}

static int32_t sj_srv_dir_phys_is_active(void *proxy)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return (comp[FL_PH_ACTIVE] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_phys_get_cmask(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int16_t *)(comp + FL_PH_MASK));
  return 1;
}

static int32_t sj_srv_dir_phys_get_cgroup(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int16_t *)(comp + FL_PH_GROUP));
  return 1;
}

SJ_SRV_API int32_t sj_srv_dir_phys_get_motor_vel(void *proxy, double *out3)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out3[0] = (double)(*(const float *)(comp + FL_PH_MOTOR_X));
  out3[1] = (double)(*(const float *)(comp + FL_PH_MOTOR_Y));
  out3[2] = (double)(*(const float *)(comp + FL_PH_MOTOR_Z));
  return 0;
}

static int32_t sj_srv_dir_phys_get_vel(void *proxy, double *out3)
{
  typedef float *(*phys_getvel_fn)(void *comp, float out[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp) return -1;
  ((phys_getvel_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_get_vel))(comp, v);
  out3[0] = (double)v[0];
  out3[1] = (double)v[1];
  out3[2] = (double)v[2];
  return 0;
}

static int32_t sj_srv_dir_phys_get_motor_speed(void *proxy, double *out)
{
  typedef float (*phys_mspeed_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((phys_mspeed_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_get_mspeed))(comp);
  return 1;
}

/* --- AnimState leaves (9) --- */
SJ_SRV_API int32_t sj_srv_dir_anim_is_cur(void *proxy, uint32_t hash)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return (*(const uint32_t *)(comp + 0x30) == hash) ? 1 : 0;
}

SJ_SRV_API int32_t sj_srv_dir_anim_get_facing(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int32_t *)(comp + 0x118));
  return 1;
}

static int32_t sj_srv_dir_anim_done(void *proxy)
{
  typedef uint8_t (*anim_done_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  return ((anim_done_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_done))(comp) ? 1 : 0;
}

static int32_t sj_srv_dir_anim_get_len(void *proxy, double *out)
{
  typedef float (*anim_len_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((anim_len_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_len))(comp);
  return 1;
}

static int32_t sj_srv_dir_anim_get_time(void *proxy, double *out)
{
  typedef float (*anim_time_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((anim_time_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_time))(comp);
  return 1;
}

static int32_t sj_srv_dir_anim_get_nframes(void *proxy, double *out)
{
  typedef uint32_t (*anim_nfr_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((anim_nfr_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_nframes))(comp);
  return 1;
}

static int32_t sj_srv_dir_anim_get_frame(void *proxy, double *out)
{
  typedef uint32_t (*anim_fr_fn)(void *comp);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint32_t fr, sentinel;
  if (!comp) return -1;
  fr = ((anim_fr_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_get_frame))(comp);
  sentinel = *(const uint32_t *)(g_srv_base + g_srv_rvas->direct.const_anim_noframe);
  if (fr == sentinel)
    return 0; /* nil */
  out[0] = (double)fr;
  return 1;
}

static int32_t sj_srv_dir_anim_set_dtmult(void *proxy, double mult)
{
  typedef void (*anim_dt_fn)(void *comp, float v);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((anim_dt_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dtmult))(comp, (float)mult);
  return 0;
}

static int32_t sj_srv_dir_anim_set_raytest(void *proxy, int32_t flag)
{
  typedef void (*anim_rt_fn)(void *comp, uint8_t v);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((anim_rt_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_raytest))(comp, flag ? 1 : 0);
  return 0;
}

/* --- Network leaf (1) --- */
static int32_t sj_srv_dir_net_get_netid(void *proxy, double *out)
{
  typedef uint64_t (*net_id_fn)(void *rep);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  void *rep;
  void *const *vtbl;
  if (!comp) return -1;
  rep = comp + 0x20;
  vtbl = *(void *const *const *)rep;
  out[0] = (double)((net_id_fn)vtbl[3])(rep); /* +0x18 */
  return 1;
}

/* --- Map leaves (2) --- */
static double sj_srv_dir_map_get_tile(void *proxy, double x, double y, double z)
{
  typedef uint16_t (*map_tile_fn)(void *comp, const float pos[3]);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  if (!comp || !*(void *const *)(comp + 0x1a0))
    return 0.0;
  pos[0] = (float)x;
  pos[1] = (float)y;
  pos[2] = (float)z;
  return (double)((map_tile_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_tile))(comp, pos);
}

static int32_t sj_srv_dir_map_is_vground(void *proxy, double x, double y, double z)
{
  typedef uint8_t (*map_vg_fn)(void *comp, const float pos[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float pos[3];
  if (!comp) return -1;
  pos[0] = (float)x;
  pos[1] = (float)y;
  pos[2] = (float)z;
  return ((map_vg_fn)(g_srv_base + g_srv_rvas->direct.fn_map_is_vground))(comp, pos) ? 1 : 0;
}

/* --- Sim leaves (4) --- */
static int32_t sj_srv_dir_sim_get_tick(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const uint32_t *)(sim + 0x90));
  return 1;
}

static int32_t sj_srv_dir_sim_get_step(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const uint32_t *)(sim + 0x80));
  return 1;
}

static int32_t sj_srv_dir_sim_get_ticktime(void *proxy, double *out)
{
  (void)proxy;
  out[0] = *(const double *)(g_srv_base + g_srv_rvas->direct.const_ticktime);
  return 1;
}

static int32_t sj_srv_dir_sim_get_nents(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  uint8_t *em;
  uintptr_t b, e;
  if (!sim) return -1;
  em = *(uint8_t **)(sim + 0x78);
  if (!em) return -1;
  b = *(const uintptr_t *)(em + 0xe0);
  e = *(const uintptr_t *)(em + 0xe8);
  out[0] = (double)((uint32_t)((e - b) >> 3));
  return 1;
}

