/* =========================================================================
** Opt 16: Fast Scalar & net_string Lua set/set_local (nv-lua-set-fast)
** ========================================================================= */

static int sj_srv_nv_set_dispatch(void *nv_ptr, lua_State *L, int is_local)
{
  FL_ROUTE(5,nv_ptr,L,is_local);
  typedef int (*nv_vfn_t)(void *, lua_State *);
  if (!fl_vm_ok(L)) return ((nv_vfn_t)((*(void *const *const *)nv_ptr)[is_local ? 6 : 7]))(nv_ptr,L);
  uint8_t *nv = (uint8_t *)nv_ptr;
  uintptr_t vtbl_addr = *(const uintptr_t *)nv;
  uintptr_t v_rva = (vtbl_addr >= g_srv_base) ? (vtbl_addr - g_srv_base) : 0;

  if (L->top > L->base) {
    const TValue *tv = L->base;
    if (L->top!=L->base+1 || (tvisnum(tv) &&
         (!isfinite(numV(tv)) || numV(tv)<-2147483648. || numV(tv)>4294967295.)) ||
        (tvisstr(tv) && memchr(strVdata(tv),0,strV(tv)->len)))
      return ((nv_vfn_t)((*(void *const *const *)nv)[is_local?6:7]))(nv,L);
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_FLOAT].vtbl_rva && tvisnum(tv)) {
      if (sj_srv_nv_apply_f32(nv, (float)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if ((v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_BYTE].vtbl_rva || v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_TINYBYTE].vtbl_rva ||
         v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_SMALLBYTE].vtbl_rva) && tvisnum(tv)) {
      if (sj_srv_nv_apply_u8(nv, (uint8_t)(int64_t)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if ((v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_SHORTINT].vtbl_rva || v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_USHORTINT].vtbl_rva) &&
        tvisnum(tv)) {
      if (sj_srv_nv_apply_u16(nv, (uint16_t)(int64_t)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if ((v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_INT].vtbl_rva || v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_UINT].vtbl_rva) &&
        tvisnum(tv)) {
      if (sj_srv_nv_apply_u32(nv, (uint32_t)(int64_t)numV(tv), is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_BOOL].vtbl_rva && tvisbool(tv)) {
      if (sj_srv_nv_apply_u8(nv, tvistrue(tv) ? 1 : 0, is_local))
        sj_srv_nv_mark_dirty(nv);
      return 0;
    }
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_HASH].vtbl_rva && (tvisstr(tv) || tvisnum(tv))) {
      uint32_t h;
      if (tvisstr(tv)) {
        const GCstr *s = strV(tv);
        h = sj_srv_string_hash_len(strdata(s), s->len);
      } else {
        h = (uint32_t)(int64_t)numV(tv);
      }
      if (is_local) {
        uint8_t fl = nv[0x08];
        *(uint32_t *)(nv + 0x40) = h;
        *(void **)(nv + 0x48) = NULL;
        if (fl != 0x0bu)
          nv[0x08] = (uint8_t)(fl | 0x0cu);
      } else if (*(uint32_t *)(nv + 0x40) != h) {
        *(uint32_t *)(nv + 0x40) = h;
        *(void **)(nv + 0x48) = NULL;
        sj_srv_nv_mark_dirty(nv);
      } else if (nv[0x08] & 0x04u) {
        sj_srv_nv_mark_dirty(nv);
      }
      return 0;
    }
    if (v_rva == g_srv_rvas->luna[SJ_WIN64_LUNA_NV_STRING].vtbl_rva && !is_local && tvisstr(tv)) {
      /* Unchanged net_string fast-skip (zero temporary RakString alloc!) */
      const uint8_t *ss = *(const uint8_t *const *)(nv + 0x40);
      if (ss && (nv[0x08] & 0x04u) == 0u) {
        const char *cur = *(const char *const *)(ss + 0x20);
        const GCstr *s = strV(tv);
        if (cur && strcmp(cur, strdata(s)) == 0)
          return 0;
      }
    }
  }
  /* Fallback to concrete vtable slot (+0x30 set_local, +0x38 set) */
  return ((nv_vfn_t)((*(void *const *const *)nv)[is_local ? 6 : 7]))(nv, L);
}

static int sj_srv_nv_set_local_hook(void *nv, lua_State *L)
{
  return sj_srv_nv_set_dispatch(nv, L, 1);
}

static int sj_srv_nv_set_hook(void *nv, lua_State *L)
{
  return sj_srv_nv_set_dispatch(nv, L, 0);
}

static int sj_srv_install_opt16_nv_fast(void)
{
  static const uint8_t sig_sl[8] = {0x48, 0x8b, 0x01, 0xff, 0x60, 0x30, 0xcc, 0xcc};
  static const uint8_t sig_st[8] = {0x48, 0x8b, 0x01, 0xff, 0x60, 0x38, 0xcc, 0xcc};
  static const uint8_t sig_md[7] = {0xc6, 0x41, 0x08, 0x0b, 0x48, 0x8b, 0x15};
  int ok = 0;

  if (!sj_srv_verify_bytes(g_srv_rvas->nv.mark_dirty, sig_md, sizeof(sig_md), "cNetVar::MarkDirty"))
    return 0;
  if (sj_srv_install_detour(g_srv_rvas->nv.set_local_thunk, sig_sl, sizeof(sig_sl), 6,
                            (uintptr_t)sj_srv_nv_set_local_hook, NULL,
                            "cNetVar::set_local"))
    ok++;
  if (sj_srv_install_detour(g_srv_rvas->nv.set_thunk, sig_st, sizeof(sig_st), 6,
                            (uintptr_t)sj_srv_nv_set_hook, NULL,
                            "cNetVar::set"))
    ok++;
  return (ok == 2);
}

