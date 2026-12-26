/* =========================================================================
** Opt 14: Connection_RM3::SendSerializeIfChanged 11-Class Clean-Entity Skip
** ========================================================================= */

SJ_SRV_API int sj_srv_rm3_comp_is_clean(const uint8_t *comp, uintptr_t exe_base)
{
  void *const *vtbl;
  uintptr_t v_rva;
  if (!comp)
    return 1;
  vtbl = *(void *const *const *)comp;
  if (!vtbl)
    return 0;
  /* Non-networked component: vtbl[+0x80] != GetNetworkInterface_This (0x22b070) */
  if (vtbl[0x80 / sizeof(void *)] != (void *)(exe_base + g_srv_rvas->rm3.comp_getnet_this))
    return 1;
  if ((uintptr_t)vtbl < exe_base)
    return 0;
  v_rva = (uintptr_t)vtbl - exe_base;

  {
    const SjWin64Rvas_Rm3 *rm3 = &g_srv_rvas->rm3;
    if (v_rva == rm3->vtbl_comp_transform)
      return (*(const uint16_t *)(comp + 0x1ba) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_animstate)
      return (*(const uint32_t *)(comp + 0xa0) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_physics)
      return (*(const uint16_t *)(comp + FL_PH_NET_DIRTY) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_light)
      return (comp[0x38] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_minimap)
      return (comp[0x3a] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_dynshadow || v_rva == rm3->vtbl_comp_dynshadow2)
      return (comp[0x2a] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_follower)
      return ((comp[0x20] & 0x02u) == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_soundemit) {
      const uint8_t *p80 = *(const uint8_t *const *)(comp + 0x80);
      if (p80 && *(void *const *)(p80 + 0x08) == *(void *const *)(p80 + 0x10) &&
          comp[0x7b] == 0u)
        return 1;
      return 0;
    }
    if (v_rva == rm3->vtbl_comp_lightwatch)
      return (comp[0x4d] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_mapexpl)
      return (comp[0x110] == 0u) ? 1 : 0;
    if (v_rva == rm3->vtbl_comp_shardcli)
      return 0;
    return 0;
  }
}

SJ_SRV_API int sj_srv_rm3_send_serialize_decide(int is_netcomp_vtbl, int has_net_id,
                                                int force_send, int is_initial,
                                                int nm_is_client, int ent_invalid,
                                                uint32_t last_mode, uint32_t bs_bits,
                                                int all_clean)
{
  if (!is_netcomp_vtbl || !has_net_id || force_send || is_initial ||
      nm_is_client || ent_invalid)
    return 0;
  if (last_mode == 2u && bs_bits == 0u)
    return 1;
  if (last_mode == 0u && bs_bits == 0u && all_clean)
    return 2;
  return 0;
}

/* Opt 14 v3: Zero-virtual-call inlined PostSerialize for 10/11 networked
   component classes (exact Build 768513 Win64 MSVC disassembly match).
   Returns 1 if handled inline, 0 to call stock vtbl[0x80]/vtbl[0xa8]. */
SJ_SRV_API int sj_srv_rm3_comp_postser_inline(uint8_t *comp, uintptr_t exe_base)
{
  void *const *vtbl;
  uintptr_t v_rva;
  if (!comp)
    return 0;
  vtbl = *(void *const *const *)comp;
  if (!vtbl)
    return 0;
  if (vtbl[0x80 / sizeof(void *)] == (void *)(exe_base + g_srv_rvas->rm3.comp_getnet_null))
    return 1;
  if ((uintptr_t)vtbl < exe_base)
    return 0;
  v_rva = (uintptr_t)vtbl - exe_base;

  {
    const SjWin64Rvas_Rm3 *rm3 = &g_srv_rvas->rm3;
    if (v_rva == rm3->vtbl_comp_transform) {
      uint16_t d;
      if (*(void *const *)(comp + 0x30) != NULL)
        return 0;
      d = *(const uint16_t *)(comp + 0x1ba);
      if (d != 0u) {
        *(uint16_t *)(comp + 0x1b8) |= (uint16_t)(d & 0xef9fu);
        *(uint16_t *)(comp + 0x1ba) = 0u;
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_animstate) {
      uint32_t d = *(const uint32_t *)(comp + 0xa0);
      uint32_t s = *(const uint32_t *)(comp + 0x9c);
      uint32_t r = ((d & 0x9efeffdfu) | s) ^ (d & 0x61010020u);
      if ((r & 4u) == 0u && comp[0x99] == 0u && *(const uint32_t *)(comp + 0x90) != 2u)
        r |= 4u;
      *(uint32_t *)(comp + 0x9c) = r;
      *(uint32_t *)(comp + 0xa0) = 0u;
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_physics) {
      uint16_t d = *(const uint16_t *)(comp + FL_PH_NET_DIRTY);
      if (d != 0u) {
        uint16_t s = *(const uint16_t *)(comp + FL_PH_NET_FLAGS);
        *(uint16_t *)(comp + FL_PH_NET_FLAGS) = (uint16_t)(((d & 0xfbfcu) | s) ^ (d & 0x0403u));
        *(uint16_t *)(comp + FL_PH_NET_DIRTY) = 0u;
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_soundemit) {
      uint8_t d = comp[0x7b];
      if (d != 0u) {
        comp[0x7b] = 0u;
        comp[0x7a] ^= (uint8_t)(d & 0x02u);
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_dynshadow || v_rva == rm3->vtbl_comp_dynshadow2) {
      uint8_t d = comp[0x2a];
      if (d != 0u) {
        comp[0x2a] = 0u;
        comp[0x29] = (uint8_t)(((d & 0xfeu) | comp[0x29]) ^ (d & 0x01u));
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_minimap) {
      uint8_t d = comp[0x3a];
      if (d != 0u) {
        comp[0x3a] = 0u;
        comp[0x39] = (uint8_t)(((d & 0xfcu) | comp[0x39]) ^ (d & 0x03u));
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_light) {
      uint8_t d = comp[0x38];
      if (d != 0u) {
        comp[0x38] = 0u;
        comp[0x37] = (uint8_t)(((d & 0xbcu) | comp[0x37]) ^ (d & 0x43u));
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_lightwatch) {
      uint8_t d = comp[0x4d];
      if (d != 0u) {
        comp[0x4d] = 0u;
        comp[0x4c] |= d;
      }
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_follower) {
      comp[0x20] &= 0xfdu;
      return 1;
    }
    if (v_rva == rm3->vtbl_comp_mapexpl)
      return 1;
    return 0;
  }
}

/* Opt 14 v3: Exact Uses32BitSize check (vtbl[+0x90] on MSVC).
   Returns 1 for MapExplorer (0x37b600), 0 for the other 10 classes (0x033b90),
   or -1 if unknown. */
SJ_SRV_API int sj_srv_rm3_comp_uses_u32_size(const uint8_t *comp, uintptr_t exe_base)
{
  void *const *vtbl;
  void *fn;
  if (!comp)
    return -1;
  vtbl = *(void *const *const *)comp;
  if (!vtbl)
    return -1;
  fn = vtbl[0x90 / sizeof(void *)];
  if (fn == (void *)(exe_base + g_srv_rvas->rm3.comp_uses32_false))
    return 0;
  if (fn == (void *)(exe_base + g_srv_rvas->rm3.comp_uses32_true))
    return 1;
  return -1;
}

/* Opt 14 v3: Write 16-bit or 32-bit length header at byte-aligned bit_ofs
   matching RakNet BitStream endianness (is_net_order==0 => big-endian). */
SJ_SRV_API void sj_srv_rm3_bs_write_len_hdr(uint8_t *buf, uint32_t bit_ofs,
                                            uint32_t len_bits, int is32,
                                            int is_net_order)
{
  uint8_t *p = buf + (bit_ofs >> 3);
  if (is32) {
    if (is_net_order) {
      p[0] = (uint8_t)(len_bits & 0xffu);
      p[1] = (uint8_t)((len_bits >> 8) & 0xffu);
      p[2] = (uint8_t)((len_bits >> 16) & 0xffu);
      p[3] = (uint8_t)((len_bits >> 24) & 0xffu);
    } else {
      p[0] = (uint8_t)((len_bits >> 24) & 0xffu);
      p[1] = (uint8_t)((len_bits >> 16) & 0xffu);
      p[2] = (uint8_t)((len_bits >> 8) & 0xffu);
      p[3] = (uint8_t)(len_bits & 0xffu);
    }
  } else {
    if (is_net_order) {
      p[0] = (uint8_t)(len_bits & 0xffu);
      p[1] = (uint8_t)((len_bits >> 8) & 0xffu);
    } else {
      p[0] = (uint8_t)((len_bits >> 8) & 0xffu);
      p[1] = (uint8_t)(len_bits & 0xffu);
    }
  }
}

typedef int (*srv_rm3_sendser_fn)(void *conn, void *lsr, void *sp, uint64_t cur_time,
                                  uint8_t force_send, void *world, uint64_t cur_tick);
typedef int (*srv_netcomp_ser_fn)(void *rep, void *sp);
typedef void (*srv_netcomp_postser_fn)(void *rep);
static srv_rm3_sendser_fn     g_srv_orig_rm3_sendser  = NULL;
static srv_netcomp_ser_fn     g_srv_orig_nc_serialize = NULL;
static srv_netcomp_postser_fn g_srv_orig_nc_postser   = NULL;

static inline void sj_srv_bs_write_aligned_zeros(uint8_t *bs, uint32_t nbytes)
{
  typedef void (*bs_write_bits_fn)(void *bs, const uint8_t *in, uint32_t bits, uint8_t right_align);
  static const uint8_t k_zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t bits = (*(uint32_t *)(bs + 0x00) + 7u) & ~7u;
  uint32_t alloc = *(const uint32_t *)(bs + 0x04);
  uint8_t *data = *(uint8_t **)(bs + 0x10);
  uint32_t nbits = nbytes << 3;
  *(uint32_t *)(bs + 0x00) = bits;
  if (data && bits + nbits <= alloc) {
    uint8_t *dst = data + (bits >> 3);
    dst[0] = 0u;
    dst[1] = 0u;
    if (nbytes == 4u) {
      dst[2] = 0u;
      dst[3] = 0u;
    }
    *(uint32_t *)(bs + 0x00) = bits + nbits;
  } else {
    ((bs_write_bits_fn)(g_srv_base + g_srv_rvas->rm3.bs_write_bits))(bs, k_zeros, nbits, 1u);
  }
}

