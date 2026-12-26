/* --- Wave 2/4 AnimState leaves --- */
static int32_t sj_srv_dir_anim_play_r26(void *proxy, const char *anim, int32_t loop)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { 0, 0, NULL };
  if (!comp) return -1;
  hs.hash = sj_srv_strptr_klei_hash(anim);
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_play))(comp, &hs, loop ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_push2(void *proxy, uint32_t hash, int32_t loop)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_push))(comp, &hs, loop ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_build(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_build))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_build_has_sym(void *proxy, uint32_t hash)
{
  typedef uint8_t (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_buildhassym))(comp, &hs) ? 1 : 0;
}

static int32_t sj_srv_dir_anim_set_bank(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bank))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_set_bank_play(void *proxy, uint32_t bank_h, uint32_t anim_h)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, const SjMsvcHashedString *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hb = { bank_h, 0, NULL };
  SjMsvcHashedString ha = { anim_h, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bankplay))(comp, &hb, &ha, 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_layer(void *proxy, int32_t layer)
{
  typedef void (*fn_t)(void *, int32_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_layer))(comp, layer);
  return 0;
}

static int32_t sj_srv_dir_anim_get_layer(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *anim;
  if (!comp) return -1;
  anim = *(uint8_t **)(comp + 0xf0);
  if (!anim) return -1;
  out[0] = (double)(*(const int32_t *)(anim + 0x4c));
  return 1;
}

static int32_t sj_srv_dir_anim_set_scale(void *proxy, double sx, double sy)
{
  typedef void (*fn_t)(void *, const float[2]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float s[2];
  if (!comp) return -1;
  s[0] = (float)sx; s[1] = (float)sy;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_scale))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_anim_set_dtest(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dtest))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_dwrite(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dwrite))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_dbias(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_dbias))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_hide(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_hide))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_show(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_show))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_hide_sym(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_hide_sym))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_show_sym(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_show_sym))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_pause(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_paused))(comp, 1);
  return 0;
}

static int32_t sj_srv_dir_anim_resume(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_paused))(comp, 0);
  return 0;
}

static int32_t sj_srv_dir_anim_set_pct(void *proxy, uint32_t hash, double pct)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_pct))(comp, &hs, (float)pct);
  return 0;
}

static int32_t sj_srv_dir_anim_set_hue(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_hue))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_sat(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_sat))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_bri(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bri))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_time(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_time))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_frame(void *proxy, int32_t f)
{
  typedef void (*fn_t)(void *, int32_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_frame))(comp, f);
  return 0;
}

static int32_t sj_srv_dir_anim_clr_allsym(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_clr_allsym))(comp);
  return 0;
}

static int32_t sj_srv_dir_anim_clr_sym(void *proxy, uint32_t hash)
{
  typedef void (*fn_t)(void *, const SjMsvcHashedString *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  SjMsvcHashedString hs = { hash, 0, NULL };
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_clr_sym))(comp, &hs);
  return 0;
}

static int32_t sj_srv_dir_anim_set_finoff(void *proxy, int32_t v)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  if (v > 7) v = 7;
  if (v < -7) v = -7;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_finoff))(comp, (uint8_t)(int8_t)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_sortord(void *proxy, int32_t v)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  if (v > 3) v = 3;
  if (v < -3) v = -3;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_sortord))(comp, (uint8_t)(int8_t)v);
  return 0;
}

static int32_t sj_srv_dir_anim_get_sortord(void *proxy, double *out)
{
  typedef int8_t (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *anim;
  void *const *vtbl;
  if (!comp) return -1;
  anim = *(uint8_t **)(comp + 0xf0);
  if (!anim) return -1;
  vtbl = *(void *const *const *)anim;
  out[0] = (double)((fn_t)vtbl[2])(anim); /* +0x10 */
  return 1;
}

static int32_t sj_srv_dir_anim_set_orient1(void *proxy, int32_t o)
{
  typedef void (*fn_t)(void *, int32_t, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_orient))(comp, o, 0.0f);
  return 0;
}

static int32_t sj_srv_dir_anim_clr_bloom(void *proxy)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bloom))(comp, NULL);
  return 0;
}

static int32_t sj_srv_dir_anim_set_bloom(void *proxy, const char *s)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !s) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_bloom))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_anim_set_haunted(void *proxy, int32_t b)
{
  /* Build 768513 cAnimStateComponent::SetHaunted (srv 0x091820 / cli 0x09cbd0)
     takes float in xmm1 (1.0f / 0.0f), NOT uint8_t in edx (Verifier #3 Check A). */
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_haunted))(comp, b ? 1.0f : 0.0f);
  return 0;
}

static int32_t sj_srv_dir_anim_set_lightovr(void *proxy, double v)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_lightovr))(comp, (float)v);
  return 0;
}

static int32_t sj_srv_dir_anim_set_floatp(void *proxy, double a, double b, double c)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp) return -1;
  v[0] = (float)a; v[1] = (float)b; v[2] = (float)c;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_set_floatp))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_anim_use_ptfilt(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_use_ptfilt))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_anim_get_curhash(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const uint32_t *)(comp + 0x30));
  return 1;
}

static int32_t sj_srv_dir_anim_get_bankhash(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const uint32_t *)(comp + 0x40));
  return 1;
}

static int32_t sj_srv_dir_anim_make_fdirty(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_anim_make_fdirty))(comp);
  return 0;
}

/* --- Wave 2 Network (+1), Map (+1), Sim (+3), NetworkProxy (9) leaves --- */
static int32_t sj_srv_dir_net_get_age(void *proxy, double *out)
{
  typedef uint8_t *(*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *cli;
  if (!comp) return -1;
  cli = ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_net_get_client))(comp);
  out[0] = cli ? (double)(*(const uint16_t *)(cli + 0x246)) : 0.0;
  return 1;
}

static double sj_srv_dir_map_get_tile_xy(void *proxy, int32_t tx, int32_t ty)
{
  typedef uint16_t (*fn_t)(void *, int32_t, int32_t);
  uint8_t *comp = *(uint8_t **)((uint8_t *)proxy + 0x08);
  if (!comp) return 0.0;
  return (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_map_get_tile_xy))(comp, tx, ty);
}

static int32_t sj_srv_dir_sim_get_statick(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const uint32_t *)(sim + 0xa0));
  return 1;
}

static int32_t sj_srv_dir_sim_get_timescale(void *proxy, double *out)
{
  uint8_t *sim = *(uint8_t **)proxy;
  if (!sim) return -1;
  out[0] = (double)(*(const float *)(sim + 0x44));
  return 1;
}

static int32_t sj_srv_dir_sim_get_ambcol(void *proxy, double *out3)
{
  uint8_t *sim = *(uint8_t **)proxy;
  uint32_t rgba;
  if (!sim) return -1;
  rgba = *(const uint32_t *)(sim + 0x1cc);
  out3[0] = (double)(rgba & 0xffu);
  out3[1] = (double)((rgba >> 8) & 0xffu);
  out3[2] = (double)((rgba >> 16) & 0xffu);
  return 0;
}

static int32_t sj_srv_dir_np_is_server(void *proxy)
{
  const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  (void)proxy;
  return (nm && nm[0x309] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_is_client(void *proxy)
{
  const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  (void)proxy;
  return (nm && nm[0x308] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_const_true(void *proxy)
{
  (void)proxy;
  return 1;
}

static int32_t sj_srv_dir_np_const_false(void *proxy)
{
  (void)proxy;
  return 0;
}

static int32_t sj_srv_dir_np_client_is_hosting(void *proxy)
{
  const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  (void)proxy;
  return (nm && *(void *const *)(nm + g_srv_rvas->np_is_hosting_off) != NULL) ? 1 : 0;
}

static inline const uint8_t *sj_srv_netmgr_listing(void)
{
  typedef const uint8_t *(*fn_t)(const void *);
  const void *nm = *(void *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  if (!nm) return NULL;
  return ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_netmgr_listing))(nm);
}

static int32_t sj_srv_dir_np_get_pvp(void *proxy)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  return (lst && lst[0x2de] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_get_srvded(void *proxy)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  return (lst && lst[0x2dc] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_get_srvclihost(void *proxy)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  return (lst && lst[0x2dd] != 0) ? 1 : 0;
}

static int32_t sj_srv_dir_np_get_maxplayers(void *proxy, double *out)
{
  const uint8_t *lst = sj_srv_netmgr_listing();
  (void)proxy;
  if (!lst) return -1;
  out[0] = (double)(*(const uint16_t *)(lst + 0x262));
  return 1;
}

