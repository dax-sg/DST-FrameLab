/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#define SJ_SRV_ISLAND_SIZE  65536U
#define SJ_SRV_DETOUR_SLOT  64U

static uint8_t *g_srv_island = NULL;
static size_t   g_srv_island_used = 0;
static size_t   g_srv_island_cap = 0;

static uint8_t *sj_srv_alloc_near_island(uintptr_t near_addr, size_t sz)
{
  SYSTEM_INFO si;
  uintptr_t gran, map_sz, off;
  const uintptr_t max_off = 0x60000000UL;

  GetSystemInfo(&si);
  gran = (uintptr_t)(si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000U);
  map_sz = (sz + gran - 1) & ~(gran - 1);

  for (off = gran; off <= max_off; off += gran) {
    uintptr_t candidates[2];
    int n = 0, k;
    candidates[n++] = (near_addr + off) & ~(gran - 1);
    if (near_addr > off + 0x100000UL)
      candidates[n++] = (near_addr - off) & ~(gran - 1);

    for (k = 0; k < n; k++) {
      MEMORY_BASIC_INFORMATION mbi;
      uintptr_t cand = candidates[k];
      void *mem;
      intptr_t diff;

      if (VirtualQuery((LPCVOID)cand, &mbi, sizeof(mbi)) == 0)
        continue;
      if (mbi.State != MEM_FREE || mbi.RegionSize < map_sz)
        continue;
      mem = VirtualAlloc((LPVOID)cand, map_sz,
                         MEM_RESERVE | MEM_COMMIT,
                         PAGE_READWRITE);
      if (!mem)
        continue;
      diff = (intptr_t)((uintptr_t)mem - near_addr);
      if (diff >= -0x70000000LL && diff <= 0x70000000LL) {
        g_srv_island_cap = (size_t)map_sz;
        return (uint8_t *)mem;
      }
      VirtualFree(mem, 0, MEM_RELEASE);
    }
  }
  return NULL;
}

static int sj_srv_verify_bytes_masked(uintptr_t rva, const uint8_t *expected,
                                      const uint8_t *mask, size_t len,
                                      const char *name)
{
  const uint8_t *p = (const uint8_t *)(g_srv_base + rva);
  size_t i;
  for (i = 0; i < len; i++) {
    if ((!mask || mask[i]) && p[i] != expected[i]) {
      if (g_srv_log) {
        g_srv_log("SrvOpt skip %s: signature mismatch at rva=0x%llx+0x%zx "
                  "(got %02x %02x %02x %02x %02x %02x %02x %02x)",
                  name, (unsigned long long)rva, i,
                  p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
      }
      return 0;
    }
  }
  return 1;
}

static int sj_srv_verify_bytes(uintptr_t rva, const uint8_t *expected,
                               size_t len, const char *name)
{
  return sj_srv_verify_bytes_masked(rva, expected, NULL, len, name);
}

static int sj_srv_verify_vtable_slot(uintptr_t vtable_rva, size_t slot_idx,
                                     uintptr_t expected_fn_rva, const char *name)
{
  uintptr_t *slot = (uintptr_t *)(g_srv_base + vtable_rva) + slot_idx;
  uintptr_t expected = g_srv_base + expected_fn_rva;
  if (*slot != expected) {
    if (g_srv_log) {
      g_srv_log("SrvOpt skip %s: vtable[0x%llx][%zu] mismatch "
                "(expected 0x%llx got 0x%llx)",
                name, (unsigned long long)vtable_rva, slot_idx,
                (unsigned long long)expected, (unsigned long long)*slot);
    }
    return 0;
  }
  return 1;
}

static int sj_srv_patch_vtable_slot(uintptr_t vtable_rva, size_t slot_idx,
                                    uintptr_t expected_fn_rva, uintptr_t new_fn,
                                    uintptr_t *out_orig, const char *name)
{
  uintptr_t *slot = (uintptr_t *)(g_srv_base + vtable_rva) + slot_idx;
  uintptr_t expected = g_srv_base + expected_fn_rva;

  if (!sj_srv_verify_vtable_slot(vtable_rva, slot_idx, expected_fn_rva, name))
    return 0;
  if (!fl_stage(slot, &new_fn, sizeof(new_fn))) return 0;
  if (out_orig)
    *out_orig = expected;
  return 1;
}

static int sj_srv_patch_bytes_masked(uintptr_t rva, const uint8_t *expected,
                                     const uint8_t *mask, size_t verify_len,
                                     size_t patch_off,
                                     const uint8_t *patch_data, size_t patch_len,
                                     const char *name)
{
  uint8_t *site = (uint8_t *)(g_srv_base + rva);

  if (!sj_srv_verify_bytes_masked(rva, expected, mask, verify_len, name))
    return 0;
  if (patch_off+patch_len > verify_len) return 0;
#if defined(FL_UNIT) && defined(FL_UNIT_PLAN)
  if(fl_audit_active) { fl_audit_off=patch_off; fl_audit_span=verify_len; }
#endif
  if (!fl_stage(site+patch_off, patch_data, patch_len)) return 0;
  return 1;
}

static int sj_srv_patch_bytes(uintptr_t rva, const uint8_t *expected,
                              size_t verify_len, size_t patch_off,
                              const uint8_t *patch_data, size_t patch_len,
                              const char *name)
{
  return sj_srv_patch_bytes_masked(rva, expected, NULL, verify_len, patch_off,
                                   patch_data, patch_len, name);
}

static int sj_srv_install_detour_masked(uintptr_t rva, const uint8_t *expected,
                                        const uint8_t *mask, size_t verify_len,
                                        size_t stolen_len,
                                        uintptr_t hook_fn, uintptr_t *out_orig,
                                        const char *name)
{
  uint8_t *site = (uint8_t *)(g_srv_base + rva);
  uint8_t *entry_stub;
  uint8_t *orig_stub;
  uintptr_t resume_addr;
  intptr_t rel;
  int32_t rel32;

  if (stolen_len < 5 || stolen_len > 16 || verify_len < stolen_len)
    return 0;
  if (!sj_srv_verify_bytes_masked(rva, expected, mask, verify_len, name))
    return 0;

  if (!g_srv_island) {
    g_srv_island = sj_srv_alloc_near_island(g_srv_base + g_srv_rvas->island_anchor,
                                            SJ_SRV_ISLAND_SIZE);
    if (!g_srv_island) {
      if (g_srv_log)
        g_srv_log("SrvOpt skip %s: VirtualAlloc near island failed", name);
      return 0;
    }
  }
  if (g_srv_island_used + SJ_SRV_DETOUR_SLOT > g_srv_island_cap) {
    if (g_srv_log)
      g_srv_log("SrvOpt skip %s: trampoline island exhausted", name);
    return 0;
  }

  entry_stub = g_srv_island + g_srv_island_used;
  orig_stub  = entry_stub + 16;
  rel = (intptr_t)(entry_stub - (site + 5));
  if (rel < INT32_MIN || rel > INT32_MAX) {
    if (g_srv_log)
      g_srv_log("SrvOpt skip %s: rel32 out of range", name);
    return 0;
  }
  rel32 = (int32_t)rel;

  /* Entry redirect: jmp qword ptr [rip+0]; <hook_fn> */
  entry_stub[0] = 0xff;
  entry_stub[1] = 0x25;
  entry_stub[2] = 0x00;
  entry_stub[3] = 0x00;
  entry_stub[4] = 0x00;
  entry_stub[5] = 0x00;
  memcpy(entry_stub + 6, &hook_fn, sizeof(hook_fn));
  entry_stub[14] = 0x90;
  entry_stub[15] = 0x90;

  /* Call-original trampoline: <stolen prologue> + abs jmp to site+stolen_len */
  memcpy(orig_stub, site, stolen_len);
  orig_stub[stolen_len + 0] = 0xff;
  orig_stub[stolen_len + 1] = 0x25;
  orig_stub[stolen_len + 2] = 0x00;
  orig_stub[stolen_len + 3] = 0x00;
  orig_stub[stolen_len + 4] = 0x00;
  orig_stub[stolen_len + 5] = 0x00;
  resume_addr = (uintptr_t)(site + stolen_len);
  memcpy(orig_stub + stolen_len + 6, &resume_addr, sizeof(resume_addr));

  FlushInstructionCache(GetCurrentProcess(), entry_stub, SJ_SRV_DETOUR_SLOT);
  if (out_orig)
    *out_orig = (uintptr_t)orig_stub;

  uint8_t redirect[16];
  memset(redirect,0x90,stolen_len);
  redirect[0]=0xe9;
  memcpy(redirect+1,&rel32,sizeof(rel32));
  if (!fl_stage(site, redirect, stolen_len)) return 0;
  g_srv_island_used += SJ_SRV_DETOUR_SLOT;
  return 1;
}

static int sj_srv_install_detour(uintptr_t rva, const uint8_t *expected,
                                 size_t verify_len, size_t stolen_len,
                                 uintptr_t hook_fn, uintptr_t *out_orig,
                                 const char *name)
{
  return sj_srv_install_detour_masked(rva, expected, NULL, verify_len,
                                      stolen_len, hook_fn, out_orig, name);
}

static uint8_t *sj_srv_alloc_island_bytes(size_t nbytes)
{
  size_t aligned = (nbytes + 15u) & ~(size_t)15u;
  uint8_t *out;
  if (!g_srv_island) {
    g_srv_island = sj_srv_alloc_near_island(g_srv_base + g_srv_rvas->island_anchor,
                                            SJ_SRV_ISLAND_SIZE);
    if (!g_srv_island)
      return NULL;
  }
  if (g_srv_island_used + aligned > g_srv_island_cap)
    return NULL;
  out = g_srv_island + g_srv_island_used;
  g_srv_island_used += aligned;
  return out;
}

static int sj_srv_patch_call_rel32_to_stub(uintptr_t call_rva,
                                           const uint8_t expected5[5],
                                           const uint8_t *stub,
                                           const char *name)
{
  uint8_t *site = (uint8_t *)(g_srv_base + call_rva);
  intptr_t rel = (intptr_t)(stub - (site + 5));
  int32_t rel32;
  uint8_t patch[5];

  if (rel < INT32_MIN || rel > INT32_MAX) {
    if (g_srv_log)
      g_srv_log("SrvOpt skip %s: call rel32 out of range", name);
    return 0;
  }
  rel32 = (int32_t)rel;
  patch[0] = 0xe8;
  memcpy(patch + 1, &rel32, 4);
  return sj_srv_patch_bytes(call_rva, expected5, 5, 0, patch, 5, name);
}
static inline cTValue *sj_srv_lj_tab_getstr_fast(const GCtab *t, const GCstr *key)
{
  const Node *n;
  uint64_t ktv;
  if (!t || !key) return NULL;
#if defined(STARVEJIT) && LJ_GC64
  if (!(t->sj_str_bloom & (1u << (key->sid & 31u))))
    return NULL;
#endif
  n = hashstr(t, key);
  ktv = ((uint64_t)LJ_TSTR << 47) | (uint64_t)(uintptr_t)key;
  do {
    if (n->key.u64 == ktv)
      return &n->val;
  } while ((n = nextnode(n)));
  return NULL;
}

