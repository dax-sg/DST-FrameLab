/* =========================================================================
** Opt 23: ReplicaManager3::SetVisibilityMask Fast (rm3-vismask-fast,
**         R29B Opt 72B-2) — ctzll bit iteration + empty OrderedList elision.
** ========================================================================= */

SJ_SRV_API int sj_srv_rm3_vismask_plan(uint64_t new_mask, uint64_t changed_bits,
                                       const uint32_t slot_sizes[64],
                                       int *out_removes, int *out_inserts,
                                       int *out_skipped_empty)
{
  uint64_t rem = changed_bits;
  int removes = 0, inserts = 0, skipped = 0;
  while (rem != 0ULL) {
    int b = __builtin_ctzll(rem);
    uint64_t bit = 1ULL << b;
    rem &= rem - 1ULL;
    if ((new_mask & bit) != 0ULL) {
      if (slot_sizes && slot_sizes[b] == 0u)
        skipped++;
      else
        removes++;
    } else {
      inserts++;
    }
  }
  if (out_removes)       *out_removes = removes;
  if (out_inserts)       *out_inserts = inserts;
  if (out_skipped_empty) *out_skipped_empty = skipped;
  return removes + inserts;
}

typedef void (*srv_rm3_set_vismask_fn)(void *rm_ptr, void *replica,
                                       uint64_t new_mask, uint64_t changed_bits);
typedef void (*srv_rm3_remove_all_maps_fn)(void *rm_ptr, void *replica);
static srv_rm3_set_vismask_fn     g_srv_orig_rm3_set_vismask = NULL;
static srv_rm3_remove_all_maps_fn g_srv_orig_rm3_remove_all_maps = NULL;

static void sj_srv_rm3_set_vismask_hook(void *rm_ptr, void *replica,
                                        uint64_t new_mask, uint64_t changed_bits)
{
  typedef uint8_t (*vis_rem_fn)(void *list, void **rep_ptr);
  typedef void (*vis_ins_fn)(void *list, void **rep_ptr, void **rep_ptr2);
  uint8_t *rm = (uint8_t *)rm_ptr;
  uint8_t *rep = (uint8_t *)replica;
  vis_rem_fn rem_fn;
  vis_ins_fn ins_fn;
  uint64_t rem;
  void *rep_local;

  /* Unified Client Opt 2 / Server Opt 23 dispatch:
     On pure client (when ClientVis is enabled), short-circuit dead OrderedList
     writes unless draining stale host entries after a host -> client transition. */
  if (g_srv_rvas->is_client) {
    if (g_srv_client_vis_opt_enabled && sj_srv_is_pure_client()) {
      if (g_srv_opt2_host_dirty) {
        if (sj_srv_opt2_rm_has_any_entries(rm_ptr)) {
          g_srv_orig_rm3_set_vismask(rm_ptr, replica, new_mask, changed_bits);
          return;
        }
        g_srv_opt2_host_dirty = 0;
      }
      *(uint64_t *)(rep + 0x190) = new_mask;
      return;
    }
    g_srv_opt2_host_dirty = 1;
    if (!g_srv_rm3_vismask_opt_enabled) {
      g_srv_orig_rm3_set_vismask(rm_ptr, replica, new_mask, changed_bits);
      return;
    }
  }

  rem_fn = (vis_rem_fn)(g_srv_base + g_srv_rvas->rm3.vis_remove);
  ins_fn = (vis_ins_fn)(g_srv_base + g_srv_rvas->rm3.vis_insert);
  rem = changed_bits;
  rep_local = replica;

  *(uint64_t *)(rep + 0x190) = new_mask;
  while (rem != 0ULL) {
    int b = __builtin_ctzll(rem);
    uint64_t bit = 1ULL << b;
    uint8_t *slot = rm + 0x8a8u + (size_t)b * 0x28u;
    rem &= rem - 1ULL;
    if ((new_mask & bit) != 0ULL) {
      if (*(const uint32_t *)(slot + 0x08) != 0u)
        (void)rem_fn(slot, &rep_local);
    } else {
      ins_fn(slot, &rep_local, &rep_local);
    }
  }
}

static void sj_srv_rm3_remove_all_maps_hook(void *rm_ptr, void *replica)
{
  if (g_srv_client_vis_opt_enabled && sj_srv_is_pure_client()) {
    if (g_srv_opt2_host_dirty) {
      if (sj_srv_opt2_rm_has_any_entries(rm_ptr)) {
        g_srv_orig_rm3_remove_all_maps(rm_ptr, replica);
        return;
      }
      g_srv_opt2_host_dirty = 0;
    }
    return;
  }
  g_srv_opt2_host_dirty = 1;
  g_srv_orig_rm3_remove_all_maps(rm_ptr, replica);
}

static int sj_srv_install_opt23_rm3_vismask(int want_rm3_vismask,
                                            int want_client_vis,
                                            int *out_vismask,
                                            int *out_clivis)
{
  static const uint8_t sig_vm[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x6c,0x24,0x18,
    0x48,0x89,0x74,0x24,0x20, 0x57
  };
  static const uint8_t sig_rm_maps[16] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x54,0x24,0x10,
    0x57, 0x48,0x83,0xec,0x20, 0x48
  };
  static const uint8_t sig_rem[12] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x74,0x24,0x10, 0x48,0x89
  };
  static const uint8_t sig_ins[12] = {
    0x48,0x89,0x5c,0x24,0x08, 0x48,0x89,0x6c,0x24,0x10, 0x48,0x89
  };
  uintptr_t orig_vm = 0, orig_rm = 0;
  int vis_ready = 0, clivis_ready = 0;
  int vm_ok = 0, rm_ok = 0;

  if (want_rm3_vismask &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.vis_remove, sig_rem, sizeof(sig_rem), "RM3::VisRemove") &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.vis_insert, sig_ins, sizeof(sig_ins), "RM3::VisInsert")) {
    vis_ready = 1;
  }
  if (want_client_vis && g_srv_rvas->is_client && g_srv_rvas->rm3.remove_all_maps &&
      sj_srv_verify_bytes(g_srv_rvas->rm3.remove_all_maps, sig_rm_maps, sizeof(sig_rm_maps),
                          "RemoveReplicaFromAllMaps")) {
    clivis_ready = 1;
  }

  if (vis_ready || clivis_ready) {
    if (sj_srv_install_detour(g_srv_rvas->rm3.set_vismask, sig_vm, sizeof(sig_vm), 15,
                              (uintptr_t)sj_srv_rm3_set_vismask_hook, &orig_vm,
                              "RM3::SetVisibilityMask")) {
      g_srv_orig_rm3_set_vismask = (srv_rm3_set_vismask_fn)orig_vm;
      vm_ok = 1;
    }
  }
  if (vm_ok && clivis_ready) {
    if (sj_srv_install_detour(g_srv_rvas->rm3.remove_all_maps, sig_rm_maps, sizeof(sig_rm_maps), 10,
                              (uintptr_t)sj_srv_rm3_remove_all_maps_hook, &orig_rm,
                              "RemoveReplicaFromAllMaps")) {
      g_srv_orig_rm3_remove_all_maps = (srv_rm3_remove_all_maps_fn)orig_rm;
      rm_ok = 1;
    }
  }

  g_srv_rm3_vismask_opt_enabled = (vm_ok && vis_ready) ? 1 : 0;
  g_srv_client_vis_opt_enabled  = (vm_ok && rm_ok) ? 1 : 0;
  if (out_vismask) *out_vismask = g_srv_rm3_vismask_opt_enabled;
  if (out_clivis)  *out_clivis  = g_srv_client_vis_opt_enabled;
  return (g_srv_rm3_vismask_opt_enabled || g_srv_client_vis_opt_enabled);
}

