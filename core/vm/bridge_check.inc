/* --- Opt 32 (Wave 12): +6 Direct-Bridge Leaves (245 -> 251 total) --- */
SJ_SRV_API void sj_srv_map_size_pack(int32_t w, int32_t h, double out[2])
{
  out[0] = (double)w;
  out[1] = (double)h;
}

static double sj_srv_dir_sim_get_realtime_w8(void *proxy)
{
  typedef int32_t (*clock_fn_t)(void);
  (void)proxy;
  {
    clock_fn_t cfn = *(const clock_fn_t *)(g_srv_base + g_srv_rvas->direct.iat_clock);
    int32_t c = cfn();
    int32_t sec = (int32_t)((float)c / 1000.0f);
    return (double)(sec * 1000);
  }
}

static int32_t sj_srv_dir_phys_clr_local_cmask_w8(void *proxy)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (comp) ((fn_t)(g_srv_base + g_srv_rvas->bullet.phys_set_collides_cpp))(comp, 0xffffu);
  return 0;
}

static int32_t sj_srv_dir_phys_set_local_cmask_w8(void *proxy, int32_t mask)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (comp) ((fn_t)(g_srv_base + g_srv_rvas->bullet.phys_set_collides_cpp))(comp, (uint16_t)mask);
  return 0;
}

#if 1 /* pure C result packing */
static int32_t sj_srv_dir_pf_get_tile_idx_w8(void *proxy, double x,
                                             double z, double *out)
{
  typedef void (*pf_pos2cell_fn)(void *pf, const float pos[3], int32_t out2[2]);
  uint8_t *pf = *(uint8_t **)((uint8_t *)proxy + 0x08);
  float pos[3];
  int32_t res[2] = { 0, 0 };
  if (!pf) return -1;
  pos[0] = (float)x; pos[1] = 0.0f; pos[2] = (float)z;
  ((pf_pos2cell_fn)(g_srv_base + g_srv_rvas->direct.fn_pf_pos_to_cell))(pf, pos, res);
  sj_srv_map_tile_xy_pack(res[0], res[1], out);
  return 0;
}

static int32_t sj_srv_dir_map_get_size_w8(void *proxy, double *out)
{
  uint8_t *map = *(uint8_t **)((uint8_t *)proxy + 0x08);
  uint8_t *grid = map ? *(uint8_t **)(map + 0x1a0) : NULL;
  if (!grid) return -1; /* Fallback to C++ warning log */
  sj_srv_map_size_pack(*(const int32_t *)(grid + 0x10),
                       *(const int32_t *)(grid + 0x14), out);
  return 0;
}
#endif

static int32_t sj_srv_dir_nv_ent_set_nil_r28(void *nv_ptr, const char *opt_str)
{
  uint8_t *nv = (uint8_t *)nv_ptr;
  if (opt_str != NULL || *(const uintptr_t *)nv != (g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_NV_ENTITY].vtbl_rva))
    return -1;
  if (*(const uint64_t *)(nv + 0x40) != UINT64_MAX) {
    *(uint64_t *)(nv + 0x40) = UINT64_MAX;
    sj_srv_nv_mark_dirty(nv);
  } else if (nv[0x08] & 0x04u) {
    sj_srv_nv_mark_dirty(nv);
  }
  return 0;
}

static int32_t sj_srv_dir_nv_ent_set_local_nil_r28(void *nv_ptr, const char *opt_str)
{
  uint8_t *nv = (uint8_t *)nv_ptr;
  if (opt_str != NULL || *(const uintptr_t *)nv != (g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_NV_ENTITY].vtbl_rva))
    return -1;
  *(uint64_t *)(nv + 0x40) = UINT64_MAX;
  if (nv[0x08] != 0x0bu)
    nv[0x08] |= 0x0cu;
  return 0;
}

/* See create.inc for the active, GC-rooted version. */
#if !LJ_HASGCARENA
#include "bridge_audit.inc"
#endif
