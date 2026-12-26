/* =========================================================================
** Opt 13: Fast C++ Proxy Hot Paths
**   - EntityProxy::HasAnyTag & HasAllTags (zero-Lua-API TValue loop)
**   - PhysicsProxy::SetCollisionMask (zero-Lua-API TValue OR loop)
**   - EntityProxy::SetParent (zero-Lua-API TValue fast path)
**   - PathfinderProxy::IsClear (zero-Lua-API TValue + direct GCtab scan)
**   - SimProxy::FindEntities_Registered (reusable vector + gather_ints)
** ========================================================================= */

SJ_SRV_API int sj_srv_tagset_match_multi(const uint32_t *tags, uint32_t count,
                                         const uint32_t *query, size_t nq,
                                         int require_all)
{
  size_t i;
  if (!query || nq == 0 || !tags || count == 0)
    return 0;
  if (require_all) {
    for (i = 0; i < nq; i++) {
      if (!sj_srv_tagset_has_tag(tags, count, query[i]))
        return 0;
    }
    return 1;
  }
  for (i = 0; i < nq; i++) {
    if (sj_srv_tagset_has_tag(tags, count, query[i]))
      return 1;
  }
  return 0;
}

/* Pathfinder::IsClear flag hash table (verified @ 0x06c271..0x06c325) */
SJ_SRV_API int sj_srv_pf_apply_flag_hash(uint8_t flags[6], uint32_t hash, uint8_t val)
{
  switch (hash) {
    case 0x2583a46fu: flags[0] = val; return 1; /* ignorecreep  -> [rdi+0] */
    case 0x6080a217u: flags[1] = val; return 1; /* ignorewalls  -> [rdi+1] */
    case 0xdb2e7e95u: flags[2] = val; return 1; /* allowocean   -> [rdi+2] */
    case 0x9390a778u: flags[3] = val; return 1; /* flags[3]     -> [rdi+3] */
    case 0x173fbd9du: flags[4] = val; return 1; /* ignoreland   -> [rdi+4] */
    case 0x5784f61fu: flags[5] = val; return 1; /* flags[5]     -> [rdi+5] */
    default: return 0;
  }
}

typedef int (*srv_proxy_mfn_t)(void *proxy, lua_State *L);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_has_any_tag FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_has_all_tags FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_set_cmask FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_set_parent FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_pf_isclear FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_find_ents_reg FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_map_tcoords FL_INIT(NULL);
FL_GLOBAL srv_proxy_mfn_t g_srv_orig_map_txy FL_INIT(NULL);

/* Opt 13 v2 (R30B Opt 73E): Trailing-nil trim length kernel for toarrayornil (0x11cda0). */
SJ_SRV_API int sj_srv_toarrayornil_trim_len(const uint8_t *is_nil_flags, int top)
{
  int n = top;
  if (!is_nil_flags || n <= 0)
    return 0;
  while (n > 0 && is_nil_flags[n - 1] != 0u)
    n--;
  return n;
}

static int sj_srv_map_get_tcoords_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(6,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_map_tcoords(proxy,L);
  /* Win64 MSVC sret ABI: (rcx=map, rdx=out_f2, r8=in_pos3) verified @ 0x06deb8! */
  typedef float *(*map_tcoords_fn)(void *map, float out2[2], const float pos[3]);
  TValue *base = L->base;
  TValue *top  = L->top;
  if ((top - base) >= 3 &&
      tvisnumber(&base[0]) && tvisnumber(&base[1]) && tvisnumber(&base[2])) {
    void *map = *(void **)((uint8_t *)proxy + 0x08);
    if (map) {
      float pos[3], out[2];
      pos[0] = (float)numberVnum(&base[0]);
      pos[1] = (float)numberVnum(&base[1]);
      pos[2] = (float)numberVnum(&base[2]);
      out[0] = 0.0f; out[1] = 0.0f;
      ((map_tcoords_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_tcoords))(map, out, pos);
      setnumV(&base[0], (double)out[0]);
      setnumV(&base[1], (double)out[1]);
      L->top = base + 2;
      return 2;
    }
  }
  return g_srv_orig_map_tcoords(proxy, L);
}

static int sj_srv_map_get_txy_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(7,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_map_txy(proxy,L);
  typedef void (*map_txy_fn)(void *map, const float pos[3], int32_t *out_x, int32_t *out_y);
  TValue *base = L->base;
  TValue *top  = L->top;
  if ((top - base) >= 3 &&
      tvisnumber(&base[0]) && tvisnumber(&base[1]) && tvisnumber(&base[2])) {
    void *map = *(void **)((uint8_t *)proxy + 0x08);
    if (map) {
      float pos[3];
      int32_t tx = 0, ty = 0;
      pos[0] = (float)numberVnum(&base[0]);
      pos[1] = (float)numberVnum(&base[1]);
      pos[2] = (float)numberVnum(&base[2]);
      ((map_txy_fn)(g_srv_base + g_srv_rvas->direct.fn_map_get_txy))(map, pos, &tx, &ty);
      setnumV(&base[0], (double)tx);
      setnumV(&base[1], (double)ty);
      L->top = base + 2;
      return 2;
    }
  }
  return g_srv_orig_map_txy(proxy, L);
}

FL_GLOBAL lua_CFunction fl_stock_array;
static int sj_srv_toarrayornil_hook(lua_State *L)
{
  FL_ROUTE(4,NULL,L,0);
  if (!fl_vm_ok(L)) return fl_stock_array(L);
  TValue *base = L->base;
  int n = (int)(L->top - base);
  while (n > 0 && tvisnil(&base[n - 1]))
    n--;
  if (n <= 0)
    return 0;
  lua_createtable(L, n, 0);
  {
    GCtab *res = tabV(L->top - 1);
    base = L->base; /* reload after potential stack grow / GC */
    if (res && res->asize > (uint32_t)n && !fl_requires_barrier(G(L), obj2gco(res))) {
      TValue *arr = tvref(res->array);
      int i;
      for (i = 0; i < n; i++)
        arr[i + 1].u64 = base[i].u64;
      return 1;
    }
  }
  {
    int i;
    for (i = 1; i <= n; i++) {
      lua_pushvalue(L, i);
      lua_rawseti(L, -2, i);
    }
    return 1;
  }
}

static int sj_srv_ent_has_multitag_fast(void *proxy, lua_State *L,
                                        int require_all, srv_proxy_mfn_t orig)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  ptrdiff_t nargs;
  uint32_t q[16];
  ptrdiff_t i;
  const SjMsvcTagSet *ts;

  if (!ent) {
    lua_pushboolean(L, 0);
    return 1;
  }
  nargs = L->top - L->base;
  if (nargs <= 0) {
    lua_pushboolean(L, 0);
    return 1;
  }
  if (nargs > 16)
    return orig(proxy, L);

  for (i = 0; i < nargs; i++) {
    const TValue *tv = L->base + i;
    if (tvisstr(tv)) {
      const GCstr *s = strV(tv);
      q[i] = sj_srv_string_hash_len(strdata(s), s->len);
    } else if (tvisnum(tv)) {
      q[i] = (uint32_t)(int64_t)numV(tv);
    } else {
      return orig(proxy, L);
    }
  }
  ts = (const SjMsvcTagSet *)(ent + 0x150);
  lua_pushboolean(L, sj_srv_tagset_match_multi(ts->data, ts->count, q,
                                               (size_t)nargs, require_all));
  return 1;
}

static int sj_srv_ent_has_any_tag_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(8,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_has_any_tag(proxy,L);
  return sj_srv_ent_has_multitag_fast(proxy, L, 0, g_srv_orig_has_any_tag);
}

static int sj_srv_ent_has_all_tags_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(9,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_has_all_tags(proxy,L);
  return sj_srv_ent_has_multitag_fast(proxy, L, 1, g_srv_orig_has_all_tags);
}

static int sj_srv_phys_set_cmask_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(10,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_set_cmask(proxy,L);
  typedef void (*set_cmask_fn)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const TValue *tv;
  uint16_t mask = 0;

  if (!comp)
    return g_srv_orig_set_cmask(proxy, L);
  for (tv = L->base; tv < L->top; tv++) {
    if (!tvisnum(tv))
      return g_srv_orig_set_cmask(proxy, L);
    mask |= (uint16_t)(int64_t)numV(tv);
  }
  ((set_cmask_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(comp, mask);
  return 0;
}

static int sj_srv_ent_set_parent_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(11,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_set_parent(proxy,L);
  const ptrdiff_t nargs = L->top - L->base;
  void *parent_proxy = NULL;
  if (nargs > 1 || nargs < 0) return g_srv_orig_set_parent(proxy,L);
  if (nargs == 1 && !tvisnil(L->base)) {
    if (!tvisudata(L->base)) return g_srv_orig_set_parent(proxy,L);
    GCudata *ud = udataV(L->base);
    if (ud->len < 0x18u) return g_srv_orig_set_parent(proxy,L);
    const uint8_t *payload = (const uint8_t *)uddata(ud);
    if (*(void *const *)(payload + 0x08) !=
          (const void *)(g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_ENTITY].tag_rva))
      return g_srv_orig_set_parent(proxy,L);
    parent_proxy = *(void *const *)payload;
    if (!parent_proxy) return g_srv_orig_set_parent(proxy,L);
  }
  /* Match the original argument list exactly when a platform, pending sleep
     callback, retired object or same-tick spawn rules out the leaf call. */
  int result = sj_srv_dir_ent_set_parent_r28(proxy, parent_proxy);
  return result < 0 ? g_srv_orig_set_parent(proxy,L) : result;
}

static int sj_srv_pf_isclear_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(12,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_pf_isclear(proxy,L);
  typedef void (*w2t_fn)(void *pf, const float pos[3], int32_t out_xy[2]);
  typedef uint8_t (*isclear_fn)(void *pf, const int32_t p1[3],
                                const int32_t p2[3], const uint8_t flags[6]);
  ptrdiff_t nargs = L->top - L->base;
  uint8_t flags[6] = {0, 0, 0, 0, 0, 0};
  float p1[3], p2[3];
  int32_t t1[3] = {2, 0, 0}, t2[3] = {2, 0, 0};
  void *pf;
  int i;

  if (nargs < 6)
    return g_srv_orig_pf_isclear(proxy, L);
  for (i = 0; i < 6; i++) {
    if (!tvisnum(L->base + i))
      return g_srv_orig_pf_isclear(proxy, L);
  }
  if (nargs >= 7 && !tvisnil(L->base + 6)) {
    const TValue *ftv = L->base + 6;
    const GCtab *t;
    uint32_t hmask, hi;
    const Node *nodes;
    if (!tvistab(ftv))
      return g_srv_orig_pf_isclear(proxy, L);
    t = tabV(ftv);
    if (t->asize > 0) {
      /* If array part has non-nil entries, fall back to stock lua_next */
      uint32_t ai;
      const TValue *arr = tvref(t->array);
      for (ai = 0; ai < t->asize; ai++) {
        if (!tvisnil(&arr[ai]))
          return g_srv_orig_pf_isclear(proxy, L);
      }
    }
    hmask = t->hmask;
    nodes = noderef(t->node);
    if (hmask > 0) {
      for (hi = 0; hi <= hmask; hi++) {
        const Node *nd = &nodes[hi];
        if (tvisnil(&nd->val))
          continue;
        if (!tvisstr(&nd->key))
          return g_srv_orig_pf_isclear(proxy, L);
        if (!tvisbool(&nd->val))
          return g_srv_orig_pf_isclear(proxy, L);
        {
          const GCstr *ks = strV(&nd->key);
          uint32_t h = sj_srv_string_hash_len(strdata(ks), ks->len);
          sj_srv_pf_apply_flag_hash(flags, h, tvistrue(&nd->val) ? 1 : 0);
        }
      }
    }
  }

  p1[0] = (float)numV(L->base + 0);
  p1[1] = (float)numV(L->base + 1);
  p1[2] = (float)numV(L->base + 2);
  p2[0] = (float)numV(L->base + 3);
  p2[1] = (float)numV(L->base + 4);
  p2[2] = (float)numV(L->base + 5);

  pf = *(void **)((uint8_t *)proxy + 0x08);
  if (!pf)
    return g_srv_orig_pf_isclear(proxy, L);
  ((w2t_fn)(g_srv_base + g_srv_rvas->proxies.pf_world_to_tile))(pf, p1, &t1[1]);
  ((w2t_fn)(g_srv_base + g_srv_rvas->proxies.pf_world_to_tile))(pf, p2, &t2[1]);
  lua_pushboolean(L, ((isclear_fn)(g_srv_base + g_srv_rvas->proxies.pf_is_clear_cpp))(
                         pf, t1, t2, flags) ? 1 : 0);
  return 1;
}

static SjMsvcPtrVec g_srv_fereg_vec = { NULL, NULL, NULL, NULL };

static int sj_srv_sim_find_ents_reg_hook(void *proxy, lua_State *L)
{
  FL_ROUTE(13,proxy,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_find_ents_reg(proxy,L);
  typedef void (*em_fereg_fn)(void *em, const float pos[3], float radius,
                              uint16_t reg_id, SjMsvcPtrVec *out_vec);
  ptrdiff_t nargs = L->top - L->base;
  uint8_t *sim, *em;
  float pos[3], radius;
  double reg_d;
  uint16_t reg_id;
  size_t count, i;
  int32_t guid_stack[256];
  int32_t *guids = guid_stack;
  int ents_idx, res_idx;

  if (nargs < 5 || !tvisnum(L->base + 0) || !tvisnum(L->base + 1) ||
      !tvisnum(L->base + 2) || !tvisnum(L->base + 3) || !tvisnum(L->base + 4)) {
    return g_srv_orig_find_ents_reg(proxy, L);
  }
  sim = *(uint8_t **)proxy;
  em  = sim ? *(uint8_t **)(sim + 0x78) : NULL;
  if (!em)
    return g_srv_orig_find_ents_reg(proxy, L);

  for(int a=0;a<5;a++) if (!isfinite(numV(L->base+a)) || fabs(numV(L->base+a))>1000000.)
    return g_srv_orig_find_ents_reg(proxy,L);
  pos[0] = (float)numV(L->base + 0);
  pos[1] = (float)numV(L->base + 1);
  pos[2] = (float)numV(L->base + 2);
  radius = (float)numV(L->base + 3);
  reg_d  = numV(L->base + 4);
  reg_id = (reg_d >= 0.0 && reg_d < 65536.0) ? (uint16_t)(int64_t)reg_d : 0xffffu;

  /* Reuse persistent vector buffer across calls (zero malloc/free per call!) */
  if (!g_srv_fereg_vec.begin && g_srv_vec_reserve)
    g_srv_vec_reserve(&g_srv_fereg_vec, 64);
  g_srv_fereg_vec.end = g_srv_fereg_vec.begin;

  ((em_fereg_fn)(g_srv_base + g_srv_rvas->proxies.em_find_ents_reg))(
      em, pos, radius, reg_id, &g_srv_fereg_vec);

  count = (g_srv_fereg_vec.begin && g_srv_fereg_vec.end > g_srv_fereg_vec.begin)
              ? (size_t)(g_srv_fereg_vec.end - g_srv_fereg_vec.begin)
              : 0;

  if (count>65536) return g_srv_orig_find_ents_reg(proxy,L);
  if (count>256) {
    guids=(int32_t*)malloc(count*sizeof(*guids));
    if (!guids) return g_srv_orig_find_ents_reg(proxy,L);
  }
  for (i=0;i<count;i++) {
    const uint8_t *ent=(const uint8_t*)g_srv_fereg_vec.begin[i];
    guids[i]=(int32_t)*(const uint32_t*)(ent+8);
  }
  lua_getfield(L,LUA_GLOBALSINDEX,"Ents");
  ents_idx=lua_gettop(L);
  if(!tvistab(L->top-1)) {
    lua_pop(L,1);
    if (guids!=guid_stack) free(guids);
    return g_srv_orig_find_ents_reg(proxy,L);
  }
  lua_createtable(L,(int)count,0);
  res_idx=lua_gettop(L);
  const GCtab *source=tabV(L->top-2);
  GCtab *result=tabV(L->top-1);
  int dest=1;
  if (!tabref(source->metatable) && result->asize>count &&
      !fl_requires_barrier(G(L),obj2gco(result))) {
    TValue *array=tvref(result->array);
    for(i=0;i<count;i++) {
      cTValue *v=sj_lj_tab_getu32_fast(source,(uint32_t)guids[i]);
      if (v && !tvisnil(v)) array[dest++].u64=v->u64;
    }
    ++fl_registered_fast;
  } else {
    for(i=0;i<count;i++) {
      lua_rawgeti(L,ents_idx,guids[i]);
      if (!lua_isnil(L,-1)) lua_rawseti(L,res_idx,dest++);
      else lua_pop(L,1);
    }
  }
  if(guids!=guid_stack) free(guids);
  lua_remove(L, ents_idx);
  return 1;
}

static int sj_srv_install_opt13_proxies(void)
{
  static const uint8_t sig_any[16] = {
    0x40, 0x56, 0x57, 0x41, 0x55, 0x48, 0x83, 0xec,
    0x40, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x49, 0x08
  };
  static const uint8_t sig_all[16] = {
    0x40, 0x56, 0x57, 0x41, 0x54, 0x48, 0x83, 0xec,
    0x40, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x49, 0x08
  };
  static const uint8_t sig_cm[16] = {
    0x48, 0x89, 0x6c, 0x24, 0x20, 0x56, 0x48, 0x83,
    0xec, 0x20, 0x48, 0x8b, 0xf2, 0x48, 0x8b, 0xe9
  };
  static const uint8_t sig_sp[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x56, 0x48, 0x83,
    0xec, 0x20, 0x48, 0x8b, 0xd9, 0x48, 0x8b, 0x49
  };
  static const uint8_t sig_sp_cpp[8] = {
    0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74
  };
  static const uint8_t sig_pf[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x10, 0x48,
    0x89, 0x70, 0x18, 0x57, 0x48, 0x81, 0xec, 0xb0
  };
  static const uint8_t sig_w2t[8] = {
    0x48, 0x8b, 0x41, 0x20, 0xf3, 0x0f, 0x10, 0x25
  };
  static const uint8_t sig_pfc[8] = {
    0x4c, 0x89, 0x4c, 0x24, 0x20, 0x48, 0x89, 0x4c
  };
  static const uint8_t sig_fer[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x57, 0x48, 0x81, 0xec, 0x80, 0x00
  };
  static const uint8_t sig_emfer[8] = {
    0x40, 0x57, 0x48, 0x83, 0xec, 0x60, 0x0f, 0xb7
  };
  uintptr_t orig = 0;
  int n = 0;

  if (sj_srv_install_detour(g_srv_rvas->proxies.ent_has_any_tag, sig_any, sizeof(sig_any), 9,
                            (uintptr_t)sj_srv_ent_has_any_tag_hook, &orig,
                            "EntityProxy::HasAnyTag")) {
    g_srv_orig_has_any_tag = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_install_detour(g_srv_rvas->proxies.ent_has_all_tags, sig_all, sizeof(sig_all), 9,
                            (uintptr_t)sj_srv_ent_has_all_tags_hook, &orig,
                            "EntityProxy::HasAllTags")) {
    g_srv_orig_has_all_tags = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_install_detour(g_srv_rvas->proxies.phys_set_cmask_proxy, sig_cm, sizeof(sig_cm), 10,
                            (uintptr_t)sj_srv_phys_set_cmask_hook, &orig,
                            "PhysicsProxy::SetCollisionMask")) {
    g_srv_orig_set_cmask = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->proxies.ent_set_parent_cpp, sig_sp_cpp, 8, "cEntity::SetParent") &&
      sj_srv_install_detour(g_srv_rvas->proxies.ent_set_parent_proxy, sig_sp, sizeof(sig_sp), 10,
                            (uintptr_t)sj_srv_ent_set_parent_hook, &orig,
                            "EntityProxy::SetParent")) {
    g_srv_orig_set_parent = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->proxies.pf_world_to_tile, sig_w2t, 8, "cPF::WorldToTile") &&
      sj_srv_verify_bytes(g_srv_rvas->proxies.pf_is_clear_cpp, sig_pfc, 8, "cPF::IsClear") &&
      sj_srv_install_detour(g_srv_rvas->proxies.pf_is_clear_proxy, sig_pf, sizeof(sig_pf), 7,
                            (uintptr_t)sj_srv_pf_isclear_hook, &orig,
                            "PathfinderProxy::IsClear")) {
    g_srv_orig_pf_isclear = (srv_proxy_mfn_t)orig;
    n++;
  }
  if (sj_srv_verify_bytes(g_srv_rvas->proxies.em_find_ents_reg, sig_emfer, 8, "cEM::FindEntsReg") &&
      sj_srv_install_detour(g_srv_rvas->proxies.sim_find_ents_reg, sig_fer, sizeof(sig_fer), 10,
                            (uintptr_t)sj_srv_sim_find_ents_reg_hook, &orig,
                            "SimProxy::FindEntities_Registered")) {
    g_srv_orig_find_ents_reg = (srv_proxy_mfn_t)orig;
    n++;
  }
  /* Opt 13 v2 (R30B Opt 73E): Fast zero-Lua-API TValue hooks (+3 -> 9 total) */
  {
    static const uint8_t sig_mtc[16] = {
      0x48,0x89,0x5c,0x24,0x10, 0x57, 0x48,0x83,0xec,0x40,
      0x48,0x8b,0xfa, 0x48,0x8b,0xd9
    };
    static const uint8_t sig_mtc_cpp[8] = {
      0x4c,0x8b,0x89,0xa0,0x01,0x00,0x00, 0xf3
    };
    static const uint8_t sig_mtxy[16] = {
      0x48,0x89,0x5c,0x24,0x10, 0x57, 0x48,0x83,0xec,0x30,
      0x48,0x8b,0xfa, 0x48,0x8b,0xd9
    };
    static const uint8_t sig_mtxy_cpp[8] = {
      0x48,0x8b,0x81,0xa0,0x01,0x00,0x00, 0xf3
    };
    static const uint8_t sig_taon[16] = {
      0x48,0x89,0x5c,0x24,0x08, 0x57, 0x48,0x83,0xec,0x20,
      0x48,0x8b,0xf9, 0xe8,0x00,0x00
    };
    static const uint8_t mask_taon[16] = {
      0xff,0xff,0xff,0xff,0xff, 0xff, 0xff,0xff,0xff,0xff,
      0xff,0xff,0xff, 0xff,0x00,0x00
    };
    if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tcoords, sig_mtc_cpp, 8, "Map::GetTileCoords_cpp") &&
        sj_srv_install_detour(g_srv_rvas->proxies.map_get_tcoords_proxy, sig_mtc, sizeof(sig_mtc), 10,
                              (uintptr_t)sj_srv_map_get_tcoords_hook, &orig,
                              "MapProxy::GetTileCoordsAtPoint")) {
      g_srv_orig_map_tcoords = (srv_proxy_mfn_t)orig;
      n++;
    }
    if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_txy, sig_mtxy_cpp, 8, "Map::GetTileXY_cpp") &&
        sj_srv_install_detour(g_srv_rvas->proxies.map_get_txy_proxy, sig_mtxy, sizeof(sig_mtxy), 10,
                              (uintptr_t)sj_srv_map_get_txy_hook, &orig,
                              "MapProxy::GetTileXYAtPoint")) {
      g_srv_orig_map_txy = (srv_proxy_mfn_t)orig;
      n++;
    }
    if (sj_srv_install_detour_masked(g_srv_rvas->proxies.lua_toarrayornil, sig_taon, mask_taon,
                                     sizeof(sig_taon), 10,
                                     (uintptr_t)sj_srv_toarrayornil_hook, &orig,
                                     "toarrayornil")) {
      fl_stock_array=(lua_CFunction)orig;
      n++;
    }
  }
  return n;
}

