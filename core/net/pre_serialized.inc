/* Opt 31 (Opt 75C): RM3::Update dirty-only alreadyPreSerialized reset state */
#ifndef SJ_SRV_RM3_PRESER_MAX
#define SJ_SRV_RM3_PRESER_MAX 4096u
typedef struct SjSrvRm3PreSerState {
  uint8_t *dirty[SJ_SRV_RM3_PRESER_MAX];
  uint32_t count;
  uint8_t  any_serialized;
  uint8_t  overflow;
} SjSrvRm3PreSerState;
#endif

static SjSrvRm3PreSerState g_srv_rm3_preser;
static void *g_srv_rm3_preser_last_world = NULL;

void sj_srv_rm3_preser_on_reset(void)
{
  g_srv_rm3_preser.count = 0u;
  g_srv_rm3_preser.any_serialized = 1u;
  g_srv_rm3_preser.overflow = 1u;
  g_srv_rm3_preser_last_world = NULL;
}

SJ_SRV_API void sj_srv_rm3_preser_mark_dirty(SjSrvRm3PreSerState *st, uint8_t *replica)
{
  if (!st || !replica) return;
  st->any_serialized = 1u;
  if (st->overflow) return;
  if (st->count < SJ_SRV_RM3_PRESER_MAX)
    st->dirty[st->count++] = replica;
  else
    st->overflow = 1u;
}

SJ_SRV_API void sj_srv_rm3_preser_on_deref(SjSrvRm3PreSerState *st, const void *replica)
{
  uint32_t i;
  if (!st || !replica || !st->any_serialized || st->count == 0u)
    return;
  for (i = 0u; i < st->count; i++) {
    if ((const void *)st->dirty[i] == replica)
      st->dirty[i] = NULL;
  }
}

SJ_SRV_API int sj_srv_rm3_preser_reset_tick(SjSrvRm3PreSerState *st,
                                            void *const *all_replicas,
                                            uint32_t all_count)
{
  uint32_t i;
  if (!st || !st->any_serialized)
    return 0; /* O(1) instant skip: nothing serialized last tick! */
  if (!st->overflow) {
    for (i = 0u; i < st->count; i++) {
      uint8_t *r = st->dirty[i];
      if (r) r[0x178] = 0u;
    }
    st->count = 0u;
    st->any_serialized = 0u;
    return 1; /* Dirty-only O(D) clear! */
  }
  if (all_replicas) {
    for (i = 0u; i < all_count; i++) {
      uint8_t *r = (uint8_t *)all_replicas[i];
      if (r) r[0x178] = 0u;
    }
  }
  st->count = 0u;
  st->any_serialized = 0u;
  st->overflow = 0u;
  return 2; /* Stock fallback clear on >4096 overflow */
}

static void sj_srv_rm3_preser_entry(void *world)
{
  if (sj_srv_is_pure_client()) {
    /* On pure client, perform the stock clear loop and reset host tracking. */
    if (world) {
      void *const *arr = *(void *const *const *)((const uint8_t *)world + 0x10);
      uint32_t cnt     = *(const uint32_t *)((const uint8_t *)world + 0x18);
      if (arr) {
        uint32_t i;
        for (i = 0u; i < cnt; i++) {
          uint8_t *r = (uint8_t *)arr[i];
          if (r) r[0x178] = 0u;
        }
      }
    }
    g_srv_rm3_preser.count = 0u;
    g_srv_rm3_preser.any_serialized = 0u;
    g_srv_rm3_preser.overflow = 0u;
    g_srv_rm3_preser_last_world = NULL;
    return;
  }
  if (__builtin_expect(g_srv_rm3_preser_last_world != NULL &&
                       g_srv_rm3_preser_last_world != world, 0)) {
    g_srv_rm3_preser.count = 0u;
    g_srv_rm3_preser.any_serialized = 1u;
    g_srv_rm3_preser.overflow = 1u;
  }
  g_srv_rm3_preser_last_world = world;
  if (!g_srv_rm3_preser.any_serialized)
    return;
  if (world) {
    void *const *arr = *(void *const *const *)((const uint8_t *)world + 0x10);
    uint32_t cnt     = *(const uint32_t *)((const uint8_t *)world + 0x18);
    (void)sj_srv_rm3_preser_reset_tick(&g_srv_rm3_preser, arr, cnt);
  } else {
    (void)sj_srv_rm3_preser_reset_tick(&g_srv_rm3_preser, NULL, 0u);
  }
}

typedef void (*srv_rm3_deref_fn)(void *rm3, void *replica, uint8_t world_id);
typedef void (*srv_rm3_dereflist_fn)(void *rm3, void *list_ptr, void *out_list, uint8_t world_id);
static srv_rm3_deref_fn     g_srv_orig_rm3_deref = NULL;
static srv_rm3_dereflist_fn g_srv_orig_rm3_dereflist = NULL;

static void sj_srv_rm3_deref_hook(void *rm3, void *replica, uint8_t world_id)
{
  if (!sj_srv_is_pure_client() && g_srv_rm3_preser.any_serialized && replica)
    sj_srv_rm3_preser_on_deref(&g_srv_rm3_preser, replica);
  g_srv_orig_rm3_deref(rm3, replica, world_id);
}

static void sj_srv_rm3_dereflist_hook(void *rm3, void *list_ptr, void *out_list, uint8_t world_id)
{
  if (!sj_srv_is_pure_client() && g_srv_rm3_preser.any_serialized && list_ptr) {
    void *const *arr = *(void *const *const *)list_ptr;
    uint32_t cnt     = *(const uint32_t *)((const uint8_t *)list_ptr + 0x08);
    if (arr && cnt > 0u) {
      if (cnt > 64u) {
        /* Large batch deref: trigger safe stock fallback on next Update tick! */
        g_srv_rm3_preser.overflow = 1u;
      } else {
        uint32_t i;
        for (i = 0u; i < cnt; i++)
          sj_srv_rm3_preser_on_deref(&g_srv_rm3_preser, arr[i]);
      }
    }
  }
  g_srv_orig_rm3_dereflist(rm3, list_ptr, out_list, world_id);
}

static int sj_srv_install_opt31_rm3_preser(int opt14_clean_ok)
{
  static const uint8_t sig_deref[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x41
  };
  static const uint8_t sig_dereflist[16] = {
    0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x54, 0x41, 0x55,
    0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xa0
  };
  static const uint8_t sig_preser_loop[45] = {
    0x45, 0x8b, 0xdd, 0x45, 0x39, 0x6e, 0x18, 0x76, 0x24,
    0x49, 0x8b, 0xd5, 0x0f, 0x1f, 0x40, 0x00, 0x49, 0x8b,
    0x46, 0x10, 0x41, 0xff, 0xc3, 0x48, 0x83, 0xc2, 0x08,
    0x48, 0x8b, 0x4c, 0x02, 0xf8, 0x44, 0x88, 0xa9, 0x78,
    0x01, 0x00, 0x00, 0x45, 0x3b, 0x5e, 0x18, 0x72, 0xe3
  };
  uintptr_t o_d = 0, o_dl = 0;
  uint8_t *stub;
  uint8_t *target;
  intptr_t rel;

  if (!opt14_clean_ok)
    return 0;
  if (!sj_srv_verify_bytes(g_srv_rvas->rm3.update_preser, sig_preser_loop,
                           sizeof(sig_preser_loop), "RM3::Update_PreSerLoop"))
    return 0;
  if (!sj_srv_install_detour(g_srv_rvas->rm3.dereference, sig_deref, sizeof(sig_deref), 10,
                             (uintptr_t)sj_srv_rm3_deref_hook, &o_d,
                             "RM3::Dereference"))
    return 0;
  g_srv_orig_rm3_deref = (srv_rm3_deref_fn)o_d;
  if (!sj_srv_install_detour(g_srv_rvas->rm3.dereference_list, sig_dereflist, sizeof(sig_dereflist), 12,
                             (uintptr_t)sj_srv_rm3_dereflist_hook, &o_dl,
                             "RM3::DereferenceList"))
    return 0;
  g_srv_orig_rm3_dereflist = (srv_rm3_dereflist_fn)o_dl;
  g_srv_opt31_deref_hooked = 1;

  stub = sj_srv_alloc_island_bytes(32);
  if (!stub)
    return 0;
  {
    uintptr_t fn_addr = (uintptr_t)sj_srv_rm3_preser_entry;
    /* mov rcx, r14; sub rsp, 0x28; mov rax, fn; call rax; add rsp, 0x28; ret */
    stub[0]  = 0x4c; stub[1]  = 0x89; stub[2]  = 0xf1;
    stub[3]  = 0x48; stub[4]  = 0x83; stub[5]  = 0xec; stub[6]  = 0x28;
    stub[7]  = 0x48; stub[8]  = 0xb8;
    memcpy(stub + 9, &fn_addr, sizeof(fn_addr));
    stub[17] = 0xff; stub[18] = 0xd0;
    stub[19] = 0x48; stub[20] = 0x83; stub[21] = 0xc4; stub[22] = 0x28;
    stub[23] = 0xc3;
    memset(stub + 24, 0x90, 8);
    FlushInstructionCache(GetCurrentProcess(), stub, 32);
  }
  target = (uint8_t *)(g_srv_base + g_srv_rvas->rm3.update_preser);
  rel = (intptr_t)stub - (intptr_t)(target + 5);
  if (rel < INT32_MIN || rel > INT32_MAX)
    return 0;
  uint8_t replacement[sizeof(sig_preser_loop)];
  memset(replacement,0x90,sizeof(replacement));
  int32_t relative=(int32_t)rel;
  replacement[0]=0xe8;
  memcpy(replacement+1,&relative,4);
  replacement[5]=0xeb;
  replacement[6]=0x26;
  if (!fl_stage(target,replacement,sizeof(replacement))) return 0;
  return 1;
}

static int sj_srv_rm3_sendser_hook(void *conn, void *lsr, void *sp, uint64_t cur_time,
                                   uint8_t force_send, void *world, uint64_t cur_tick)
{
  uint8_t *replica;
  ++fl_serializations;
  if (sj_srv_is_pure_client())
    return g_srv_orig_rm3_sendser(conn, lsr, sp, cur_time, force_send, world, cur_tick);
  replica = lsr ? *(uint8_t **)lsr : NULL;
  if (replica && replica[0x178] == 0u) {
    int is_nc = (*(void *const *)replica == (const void *)(g_srv_base + g_srv_rvas->rm3.vtbl_netcomp_rm3));
    if (is_nc) {
      uint64_t net_id = *(const uint64_t *)(replica + 0x08);
      int has_nid = (net_id != UINT64_MAX);
      int is_init = (*(void *const *)((const uint8_t *)lsr + 0x10) == NULL);
      const uint8_t *nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
      int nm_cli = (!nm || nm[0x308] != 0u);
      const uint8_t *ent = *(const uint8_t *const *)(replica - 0x08);
      int ent_inv = (!ent || ent[0x20c] != 0u);
      uint32_t last_mode = *(const uint32_t *)(replica + 0x2e8);
      uint32_t bs_bits   = *(const uint32_t *)(replica + 0x1c8);
      int all_clean = 0;
      int dec;

      if (has_nid && !force_send && !is_init && !nm_cli && !ent_inv &&
          last_mode == 0u && bs_bits == 0u) {
        if (sj_srv_rm3_ent_header_is_clean(ent[0x198], ent[0x1c1],
                                           *(const uint64_t *)(ent + 0x1b8))) {
          uint8_t *const *cb = *(uint8_t *const *const *)(ent + 0x100);
          uint8_t *const *ce = *(uint8_t *const *const *)(ent + 0x108);
          all_clean = 1;
          for (; cb < ce; cb++) {
            if (!sj_srv_rm3_comp_is_clean(*cb, g_srv_base)) {
              all_clean = 0;
              break;
            }
          }
        }
      }

      dec = sj_srv_rm3_send_serialize_decide(is_nc, has_nid, force_send != 0,
                                             is_init, nm_cli, ent_inv,
                                             last_mode, bs_bits, all_clean);
      if (dec == 1)
        return 1;
      if (dec == 2) {
        *(uint32_t *)(replica + 0x2e8) = 2u;
        return 1;
      }
    }
  }
  {
    uint8_t was_set = replica ? replica[0x178] : 1u;
    int rc = g_srv_orig_rm3_sendser(conn, lsr, sp, cur_time, force_send, world, cur_tick);
    if (replica && !was_set && replica[0x178] != 0u)
      sj_srv_rm3_preser_mark_dirty(&g_srv_rm3_preser, replica);
    return rc;
  }
}

static int sj_srv_install_opt14_rm3(int want_v3, int want_full,
                                    int *out_clean, int *out_ser, int *out_post,
                                    int *out_tags, int *out_bsw)
{
  static const uint8_t sig_ss[16] = {
    0x40, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56,
    0x48, 0x83, 0xec, 0x60, 0x48, 0x8b, 0x32, 0x4c
  };
  static const uint8_t sig_ser[16] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4c,
    0x24, 0x08, 0x56, 0x57, 0x48, 0x81, 0xec, 0xa8
  };
  static const uint8_t sig_post[16] = {
    0x40, 0x55, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0x05, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xe9
  };
  static const uint8_t mask_post[16] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff
  };
  static const uint8_t sig_ent_ser[8]  = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x6c};
  static const uint8_t sig_ent_post[8] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x40, 0x80, 0xb9};
  static const uint8_t sig_bs_wb[8]    = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c};
  static const uint8_t sig_bs_rst[8]   = {0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x08, 0xc3};
  static const uint8_t sig_gn_null[3]  = {0x33, 0xc0, 0xc3};
  static const uint8_t sig_u32_f[3]    = {0x32, 0xc0, 0xc3};
  static const uint8_t sig_u32_t[3]    = {0xb0, 0x01, 0xc3};
  static const uint8_t sig_ser_tags[16] = {
    0x40, 0x57, 0x41, 0x54, 0x41, 0x55, 0x48, 0x81,
    0xec, 0xb0, 0x01, 0x00, 0x00, 0x48, 0x8b, 0x05
  };
  static const uint8_t sig_bs_reall[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83};
  static const uint8_t sig_bs_wbs[8]   = {0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x02, 0x8b};
  uintptr_t bsw_rvas[4] = {
    g_srv_rvas->rm3.ssic_bsw_1, g_srv_rvas->rm3.ssic_bsw_2,
    g_srv_rvas->rm3.ssic_bsw_3, g_srv_rvas->rm3.ssic_bsw_4
  };
  uint8_t sig_bsw[4][5];
  uintptr_t nc_getnetid_rva = g_srv_rvas->is_client ? FL_RVA_GETNETID_CLIENT : FL_RVA_GETNETID_SERVER;
  uintptr_t nc_queryser_rva = g_srv_rvas->is_client ? FL_RVA_QUERYSER_CLIENT : FL_RVA_QUERYSER_SERVER;
  uintptr_t orig = 0;
  int ok_c = 0, ok_s = 0, ok_p = 0, ok_t = 0, ok_b = 0;
  int bi;

  for (bi = 0; bi < 4; bi++) {
    int32_t rel = (int32_t)((intptr_t)g_srv_rvas->rm3.bs_write_bs -
                            (intptr_t)(bsw_rvas[bi] + 5));
    sig_bsw[bi][0] = 0xe8;
    memcpy(&sig_bsw[bi][1], &rel, 4);
  }

  g_srv_rm3_full_enabled = (want_v3 && want_full) ? 1 : 0;

  if (!sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 3, nc_getnetid_rva, "NetComp::GetNetID") ||
      !sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 0x98 / 8, nc_queryser_rva, "NetComp::QuerySer") ||
      !sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 0xa0 / 8, g_srv_rvas->rm3.netcomp_postser, "NetComp::PostSer") ||
      !sj_srv_verify_vtable_slot(g_srv_rvas->rm3.vtbl_netcomp_rm3, 0xa8 / 8, g_srv_rvas->rm3.netcomp_serialize, "NetComp::Serialize")) {
    *out_clean = 0; *out_ser = 0; *out_post = 0; *out_tags = 0; *out_bsw = 0;
    return 0;
  }
  if (sj_srv_install_detour(g_srv_rvas->rm3.send_ser_if_chg, sig_ss, sizeof(sig_ss), 12,
                            (uintptr_t)sj_srv_rm3_sendser_hook, &orig,
                            "Connection_RM3::SendSerializeIfChanged")) {
    g_srv_orig_rm3_sendser = (srv_rm3_sendser_fn)orig;
    ok_c = 1;
  }
  if (want_v3 &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.comp_getnet_null, sig_gn_null, 3, "cComp::GetNet_Null") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.comp_uses32_false, sig_u32_f, 3, "cComp::Uses32_False") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.comp_uses32_true, sig_u32_t, 3, "cComp::Uses32_True") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.ent_serialize_fn, sig_ent_ser, 8, "cEntity::Serialize") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.ent_postser_fn, sig_ent_post, 8, "cEntity::PostSerialize") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.bs_write_bits, sig_bs_wb, 8, "BitStream::WriteBits") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.bs_reset, sig_bs_rst, 8, "BitStream::Reset")) {
    orig = 0;
    if (sj_srv_install_detour(g_srv_rvas->rm3.netcomp_serialize, sig_ser, sizeof(sig_ser), 10,
                              (uintptr_t)sj_srv_netcomp_serialize_hook, &orig,
                              "cNetworkComponent::Serialize")) {
      g_srv_orig_nc_serialize = (srv_netcomp_ser_fn)orig;
      ok_s = 1;
    }
    orig = 0;
    {
      int32_t nm_disp = 0;
      uintptr_t nm_tgt;
      memcpy(&nm_disp, (const uint8_t *)(g_srv_base + g_srv_rvas->rm3.netcomp_postser) + 9, 4);
      nm_tgt = (uintptr_t)((intptr_t)(g_srv_rvas->rm3.netcomp_postser + 13) + (intptr_t)nm_disp);
      if (nm_tgt == g_srv_rvas->g_netmgr &&
          sj_srv_install_detour_masked(g_srv_rvas->rm3.netcomp_postser, sig_post, mask_post,
                                       sizeof(sig_post), 6,
                                       (uintptr_t)sj_srv_netcomp_postser_hook, &orig,
                                       "cNetworkComponent::PostSerialize")) {
        g_srv_orig_nc_postser = (srv_netcomp_postser_fn)orig;
        ok_p = 1;
      } else if (nm_tgt != g_srv_rvas->g_netmgr && g_srv_log) {
        g_srv_log("SrvOpt skip cNetworkComponent::PostSerialize: g_netmgr disp mismatch (got 0x%llx exp 0x%llx)",
                  (unsigned long long)nm_tgt, (unsigned long long)g_srv_rvas->g_netmgr);
      }
    }
  }
  /* Opt 14 v4: Zero-alloc cEntity::SerializeTags + 4x fast BitStream::Write(BitStream*). */
  if (want_full) {
    orig = 0;
    if (sj_srv_verify_bytes(g_srv_rvas->rm3.bs_add_bits_realloc, sig_bs_reall, 8, "BitStream::AddBitsRealloc") &&
        sj_srv_install_detour(g_srv_rvas->rm3.ent_serialize_tags, sig_ser_tags, sizeof(sig_ser_tags), 13,
                              (uintptr_t)sj_srv_ent_serialize_tags_hook, &orig,
                              "cEntity::SerializeTags")) {
      g_srv_orig_ent_ser_tags = (srv_ent_ser_tags_fn)orig;
      ok_t = 1;
    }
    if (sj_srv_verify_bytes(g_srv_rvas->rm3.bs_write_bs, sig_bs_wbs, 8, "BitStream::WriteBS") &&
        sj_srv_verify_bytes(bsw_rvas[0], sig_bsw[0], 5, "SSIC::BSWrite1") &&
        sj_srv_verify_bytes(bsw_rvas[1], sig_bsw[1], 5, "SSIC::BSWrite2") &&
        sj_srv_verify_bytes(bsw_rvas[2], sig_bsw[2], 5, "SSIC::BSWrite3") &&
        sj_srv_verify_bytes(bsw_rvas[3], sig_bsw[3], 5, "SSIC::BSWrite4")) {
      uint8_t *stub = sj_srv_alloc_island_bytes(16);
      if (stub) {
        uintptr_t target = (uintptr_t)sj_srv_bs_write_bs_fast;
        stub[0] = 0xff; stub[1] = 0x25;
        stub[2] = 0x00; stub[3] = 0x00; stub[4] = 0x00; stub[5] = 0x00;
        memcpy(stub + 6, &target, sizeof(target));
        stub[14] = 0x90; stub[15] = 0x90;
        FlushInstructionCache(GetCurrentProcess(), stub, 16);
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[0], sig_bsw[0], stub, "SSIC::BSWrite1")) ok_b++;
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[1], sig_bsw[1], stub, "SSIC::BSWrite2")) ok_b++;
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[2], sig_bsw[2], stub, "SSIC::BSWrite3")) ok_b++;
        if (sj_srv_patch_call_rel32_to_stub(bsw_rvas[3], sig_bsw[3], stub, "SSIC::BSWrite4")) ok_b++;
      }
    }
  }
  *out_clean = ok_c;
  *out_ser   = ok_s;
  *out_post  = ok_p;
  *out_tags  = ok_t;
  *out_bsw   = ok_b;
  return (ok_c || ok_s || ok_p || ok_t || ok_b);
}

