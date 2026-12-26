/* =========================================================================
** Opt 9 v3: Zero-Lua-API Luna<T>::thunk Cached-MT-Node* Dispatch (33 Server
**           Proxy & net_* Classes, Coroutine/ABA-Safe + Zero-Stack-Shift
**           Entity & net_entity Inline Fast Paths)
** ========================================================================= */

#define SJ_SRV_LUNA_NCLASSES 33

static inline uint8_t *sj_srv_ent_resolve(void *proxy);

/* StarveJIT 1.2.4 (MIT), STARVEJIT-2R. The tick can remain unchanged
   while PostUpdate retires an entity or its slot is reused. Check the
   identity only when retiring, including calls declined by FastMethods. */
static inline uint8_t *fl_retire_target(void *proxy)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) {
    uint32_t guid = *(const uint32_t *)(ent + 0x08);
    if (guid == UINT32_MAX || guid != *(const uint32_t *)((const uint8_t *)proxy + 0x10)) {
      return NULL;
    }
  }
  return ent;
}

static inline int fl_retire_fallback(lua_State *L, void *obj, lua_CFunction original)
{
  if (!fl_retire_target(obj)) {
    L->top = L->base;
    return 0;
  }
  /* Keep self and all arguments rooted. DST owns the call and its result. */
  return original(L);
}

static inline void     sj_srv_nv_mark_dirty(void *nv);

SJ_SRV_API int sj_srv_luna_cached_mt_valid(const void *reg_tab,
                                           const void *cached_reg_tab,
                                           uint32_t reg_hmask,
                                           uint32_t cached_reg_hmask,
                                           const void *cached_node,
                                           const void *node_key_str,
                                           const void *cn_str,
                                           int node_val_istab,
                                           const void *node_val_tab,
                                           const void *mt)
{
  if (!reg_tab || reg_tab != cached_reg_tab)
    return 0;
  if (reg_hmask != cached_reg_hmask)
    return 0;
  if (!cached_node || !cn_str || node_key_str != cn_str)
    return 0;
  if (!node_val_istab || !mt || node_val_tab != mt)
    return 0;
  return 1;
}

typedef struct SjSrvLunaSlot {
  const char    *class_name;
  uintptr_t      thunk_rva;
  uintptr_t      tag_rva;
  lua_CFunction  orig_thunk;
  global_State  *cached_g;
  const GCtab   *cached_reg_tab;
  uint32_t       cached_reg_hmask;
  const Node    *cached_mt_node;
  const GCstr   *cached_cn_str;
  const GCtab   *cached_mt;
} SjSrvLunaSlot;

FL_GLOBAL SjSrvLunaSlot g_srv_luna[SJ_SRV_LUNA_NCLASSES];

typedef struct SjSrvLunaFastRegs {
  uintptr_t ent_is_valid;
  uintptr_t ent_has_tag;
  uintptr_t ent_has_any_tag;
  uintptr_t ent_has_all_tags;
  uintptr_t ent_get_parent;
  uintptr_t ent_get_platform;
  uintptr_t ent_retire;
  uintptr_t phys_set_cmask;
  uintptr_t anim_set_addcol;
  uintptr_t anim_set_multcol;
  uintptr_t anim_ovr_multcol;
  uintptr_t sim_create_ent;
  uintptr_t sim_spawn_prefab;
  uintptr_t sim_find_ents;
  uintptr_t sim_register_tags, sim_registered;
  uintptr_t nv_ent_value;
  uintptr_t nv_ent_set;
  uintptr_t nv_ent_set_local;
} SjSrvLunaFastRegs;

FL_GLOBAL SjSrvLunaFastRegs g_srv_luna_fast;

static void sj_srv_init_luna_tables(void)
{
  size_t i;
  const SjWin64EngineRvas *R = g_srv_rvas;
  memset(g_srv_luna, 0, sizeof(g_srv_luna));
  memset(&g_srv_luna_fast, 0, sizeof(g_srv_luna_fast));
  if (!R || !g_srv_base)
    return;
  for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
    g_srv_luna[i].class_name = R->luna[i].class_name;
    g_srv_luna[i].thunk_rva  = R->luna[i].thunk_rva;
    g_srv_luna[i].tag_rva    = R->luna[i].tag_rva;
  }
  g_srv_luna_fast.ent_is_valid     = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "IsValid");
  g_srv_luna_fast.ent_has_tag      = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "HasTag");
  g_srv_luna_fast.ent_has_any_tag  = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "HasAnyTag");
  g_srv_luna_fast.ent_has_all_tags = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "HasAllTags");
  g_srv_luna_fast.ent_get_parent   = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "GetParent");
  g_srv_luna_fast.ent_get_platform = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "GetPlatform");
  g_srv_luna_fast.ent_retire       = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ENTITY].reg_table_rva, "Retire");
  g_srv_luna_fast.phys_set_cmask   = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_PHYSICS].reg_table_rva, "SetCollisionMask");
  g_srv_luna_fast.anim_set_addcol  = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ANIMSTATE].reg_table_rva, "SetAddColour");
  g_srv_luna_fast.anim_set_multcol = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ANIMSTATE].reg_table_rva, "SetMultColour");
  g_srv_luna_fast.anim_ovr_multcol = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_ANIMSTATE].reg_table_rva, "OverrideMultColour");
  g_srv_luna_fast.sim_create_ent   = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "CreateEntity");
  g_srv_luna_fast.sim_spawn_prefab = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "SpawnPrefab");
  g_srv_luna_fast.sim_register_tags = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "RegisterFindTags");
  g_srv_luna_fast.sim_registered    = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "FindEntities_Registered");
  g_srv_luna_fast.sim_find_ents    = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_SIM].reg_table_rva, "FindEntities");
  g_srv_luna_fast.nv_ent_value     = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_NV_ENTITY].reg_table_rva, "value");
  g_srv_luna_fast.nv_ent_set       = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_NV_ENTITY].reg_table_rva, "set");
  g_srv_luna_fast.nv_ent_set_local = sj_win64_find_luna_reg_rva(g_srv_base, R->luna[SJ_WIN64_LUNA_NV_ENTITY].reg_table_rva, "set_local");
}

/* Only the non-arena unit installs the serializer. Both layouts invalidate
 * that same process-local state on a world or VM transition. */
#ifdef FL_NAMESPACED
#define sj_srv_rm3_preser_on_reset FL_UNIQUE(sj_srv_rm3_preser_on_reset)
#endif
void sj_srv_rm3_preser_on_reset(void);
static void sj_srv_pw_ro_reset(void);
static void sj_srv_pw_ro_reset_if_g(global_State *g);

static void sj_srv_purge_lua_caches(void)
{
  int i;
  for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
    g_srv_luna[i].cached_g         = NULL;
    g_srv_luna[i].cached_reg_tab   = NULL;
    g_srv_luna[i].cached_reg_hmask = 0u;
    g_srv_luna[i].cached_mt_node   = NULL;
    g_srv_luna[i].cached_cn_str    = NULL;
    g_srv_luna[i].cached_mt        = NULL;
  }
  g_srv_lua_cache_g   = NULL;
  g_srv_ents_key_ref = LUA_NOREF;
  g_srv_entity_lo_ref = LUA_NOREF;
  g_srv_entity_hi_ref = LUA_NOREF;
  g_srv_ent_mt_ref    = LUA_NOREF;
  sj_srv_pw_ro_reset();
  sj_srv_fe_cell_snap_invalidate();
  sj_srv_rm3_preser_on_reset();
}

/* Opt 9 v4 (R29B Opt 72C): SimProxy::SpawnPrefab nil-tail arg validator +
   zero-stack-shift Luna<SimProxy>::thunk fast path. */
SJ_SRV_API int sj_srv_sim_spawnprefab_args_ok(int nargs, int arg0_is_str,
                                              int tail_all_nil, int sim_state)
{
  if (sim_state == 2)
    return 0; /* Shutting down -> return nil (handled separately). */
  if (nargs < 1 || nargs > 5 || !arg0_is_str)
    return 0;
  if (nargs > 1 && !tail_all_nil)
    return 0;
  return 1;
}

static int sj_srv_sim_rethrow_lua_err(lua_State *L)
{
  return lua_error(L);
}

static int sj_srv_sim_spawn_prefab_luna(void *sim_proxy, lua_State *L)
{
  typedef void *(*em_get_guid_fn)(void *em, uint32_t guid);
  typedef void (*ent_on_spawn_fn)(void *ent);
  typedef void (*nm_ref_fn)(void *nm, void *netcomp);
  typedef uint8_t (*sim_call_lua_fn)(void *sim, int nargs, int nresults);
  uint8_t *sim, *sim_state;
  TValue *base, *top;
  int nargs, k, tail_nil = 1, state_val;

  if (!g_srv_spawn_prefab_ok || !sim_proxy || !L)
    return -1;
  sim = *(uint8_t *const *)sim_proxy;
  if (!sim)
    return -1;
  sim_state = *(uint8_t *const *)(sim + 0xb8);
  if (!sim_state)
    return -1;
  state_val = *(const int32_t *)(sim_state + 0x20);
  base = L->base;
  top  = L->top;
  if (state_val == 2) {
    setnilV(base);
    L->top = base + 1;
    return 1;
  }
  if (L != *(lua_State *const *)(sim + 0xb0))
    return -1;
  nargs = (int)(top - base) - 1;
  if (nargs < 1 || nargs > 5 || !tvisstr(&base[1]))
    return -1;
  for (k = 2; k <= nargs; k++) {
    if (!tvisnil(&base[k])) {
      tail_nil = 0;
      break;
    }
  }
  if (!sj_srv_sim_spawnprefab_args_ok(nargs, 1, tail_nil, state_val))
    return -1;

  {
    int err_ref = *(const int32_t *)(sim + 0x1a4);
    int rc;
    uint32_t guid;
    uint8_t *em, *ent, *nm;
    /* Resolve the live Lua closure on every spawn. A registry reference
       cannot detect a mod replacing this global after warmup. */
    L->top = base + 2;
    lua_rawgeti(L, LUA_REGISTRYINDEX, err_ref);
    lua_getfield(L, LUA_GLOBALSINDEX, "SpawnPrefabFromSim");
    lua_pushvalue(L, 2);
    rc = lua_pcall(L, 1, 1, 3);
    if (__builtin_expect(rc == 0, 1)) {
      TValue *res = L->top - 1;
      if (tvisnum(res))
        guid = (uint32_t)(int64_t)numV(res);
      else if (tvisint(res))
        guid = (uint32_t)intV(res);
      else
        guid = (uint32_t)luaL_checkinteger(L, -1);
      L->top = L->base + 2;
    } else {
      lua_remove(L, 3);
      lua_pushcfunction(L, sj_srv_sim_rethrow_lua_err);
      lua_insert(L, -2);
      /* Forward the captured error to the stock reporter once. Repeating
         SpawnPrefab here could duplicate side effects from a partial spawn. */
      (void)((sim_call_lua_fn)(g_srv_base + g_srv_rvas->direct.fn_sim_call_lua))(sim, 1, 0);
      L->top = L->base;
      setnilV(L->base);
      L->top = L->base + 1;
      return 1;
    }

    em = *(uint8_t **)(sim + 0x78);
    ent = em ? (uint8_t *)((em_get_guid_fn)(g_srv_base + g_srv_rvas->core.entmgr_get_by_guid))(em, guid)
             : NULL;
    if (ent) {
      ((ent_on_spawn_fn)(g_srv_base + g_srv_rvas->direct.fn_ent_on_spawned))(ent);
      nm = *(uint8_t **)(g_srv_base + g_srv_rvas->g_netmgr);
      if (nm && nm[0x309] != 0u) {
        uint8_t *nc = *(uint8_t **)(ent + 0x1d0);
        if (nc && *(void *const *)(nc + 0x68) == NULL)
          ((nm_ref_fn)(g_srv_base + g_srv_rvas->direct.fn_nm_reference))(nm, nc);
      }
      base = L->base;
      setnumV(base, (double)(*(const uint32_t *)(ent + 0x08)));
      L->top = base + 1;
      return 1;
    }
    base = L->base;
    setnilV(base);
    L->top = base + 1;
    return 1;
  }
}

static void sj_dst_opt_win64_server_on_lua_close(lua_State *L)
{
  if (g_srv_rvas && g_srv_rvas->is_client && g_srv_base && !sj_srv_is_pure_client())
    g_srv_opt2_host_dirty = 1;
#if FL_ROLE_CLIENT
  if (!L) {
    fl_reset_tags();
    memset(fl_space.choices,0,sizeof(fl_space.choices));
  }
#else
  if (!L) fl_reset_tags();
  else fl_forget_orders();
#endif /* FL_ROLE_CLIENT */
  if (!L || G(L) == g_srv_lua_cache_g) {
    sj_srv_purge_lua_caches();
    return;
  }
  {
    global_State *g = G(L);
    int i;
    for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
      if (g_srv_luna[i].cached_g == g) {
        g_srv_luna[i].cached_g         = NULL;
        g_srv_luna[i].cached_reg_tab   = NULL;
        g_srv_luna[i].cached_reg_hmask = 0u;
        g_srv_luna[i].cached_mt_node   = NULL;
        g_srv_luna[i].cached_cn_str    = NULL;
        g_srv_luna[i].cached_mt        = NULL;
      }
    }
    sj_srv_pw_ro_reset_if_g(g);
  }
  sj_srv_fe_cell_snap_invalidate();
  sj_srv_rm3_preser_on_reset();
}

static void sj_srv_warm_lua_caches(lua_State *L)
{
  global_State *g = G(L);
  if (g_srv_lua_cache_g != g) {
    sj_srv_purge_lua_caches();
    g_srv_lua_cache_g = g;
  }
  if (g_srv_ents_key_ref == LUA_NOREF) {
    lua_pushliteral(L, "Ents");
    g_srv_ents_key_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  if (g_srv_entity_lo_ref == LUA_NOREF) {
    lua_pushliteral(L, "entity");
    g_srv_entity_lo_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  if (g_srv_entity_hi_ref == LUA_NOREF) {
    lua_pushliteral(L, "Entity");
    g_srv_entity_hi_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  if (g_srv_ent_mt_ref == LUA_NOREF) {
    lua_pushliteral(L, "Entity");
    lua_rawget(L, LUA_REGISTRYINDEX);
    if (tvistab(L->top - 1))
      g_srv_ent_mt_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    else
      lua_pop(L, 1);
  }
}

static inline int sj_srv_luna_mt_matches(lua_State *L, SjSrvLunaSlot *slot,
                                         const GCtab *mt)
{
  global_State *g = G(L);
  const TValue *reg_tv;
  const GCtab *reg_tab;

  if (!mt) return 0;
  reg_tv = registry(L);
  if (!tvistab(reg_tv)) return 0;
  reg_tab = tabV(reg_tv);

  /* O(1) mutation/rehash-safe cached registry Node* check. */
  if (__builtin_expect(slot->cached_g == g && slot->cached_mt_node != NULL &&
      reg_tab==slot->cached_reg_tab && reg_tab->hmask==slot->cached_reg_hmask &&
      (uintptr_t)slot->cached_mt_node-(uintptr_t)noderef(reg_tab->node)
         < (size_t)(reg_tab->hmask+1u)*sizeof(Node), 1)) {
    const Node *cn = slot->cached_mt_node;
    if (__builtin_expect(
            sj_srv_luna_cached_mt_valid(
                reg_tab, slot->cached_reg_tab,
                reg_tab->hmask, slot->cached_reg_hmask,
                cn,
                tvisstr(&cn->key) ? (const void *)strV(&cn->key) : NULL,
                slot->cached_cn_str,
                tvistab(&cn->val) ? 1 : 0,
                tvistab(&cn->val) ? (const void *)tabV(&cn->val) : NULL,
                mt), 1))
      return 1;
  }

  /* On a miss, reacquire the key. Registry and GC can change between calls. */
  slot->cached_g=g;
  slot->cached_mt_node=NULL;
  slot->cached_cn_str=NULL;
  lua_pushstring(L,slot->class_name);
  if(tvisstr(L->top-1)) slot->cached_cn_str=strV(L->top-1);
  lua_pop(L,1);
  reg_tv=registry(L);
  if(!slot->cached_cn_str || !tvistab(reg_tv)) return 0;
  reg_tab=tabV(reg_tv);
  {
    const Node *n = hashstr(reg_tab, slot->cached_cn_str);
    uint64_t ktv = ((uint64_t)LJ_TSTR << 47) | (uint64_t)(uintptr_t)slot->cached_cn_str;
    do {
      if (n->key.u64 == ktv) {
        if (tvistab(&n->val)) {
          const GCtab *found_mt = tabV(&n->val);
          slot->cached_reg_tab   = reg_tab;
          slot->cached_reg_hmask = reg_tab->hmask;
          slot->cached_mt_node   = n;
          slot->cached_mt        = found_mt;
          return (found_mt == mt) ? 1 : 0;
        }
        return 0;
      }
    } while ((n = nextnode(n)));
  }
  return 0;
}

static inline uint8_t sj_srv_clamp_col_u8(float v)
{
  float t = v * 255.0f + 0.5f;
  if (!(255.0f > t)) t = 255.0f;
  if (!(t > 0.0f)) t = 0.0f;
  return (uint8_t)(int32_t)t;
}

SJ_SRV_API uint32_t sj_srv_pack_rgba_f4(float r, float g, float b, float a)
{
  return (uint32_t)sj_srv_clamp_col_u8(r) |
         ((uint32_t)sj_srv_clamp_col_u8(g) << 8) |
         ((uint32_t)sj_srv_clamp_col_u8(b) << 16) |
         ((uint32_t)sj_srv_clamp_col_u8(a) << 24);
}

FL_GLOBAL int g_srv_anim_col_verified FL_INIT(0);

static inline uint8_t *sj_srv_comp_resolve(void *proxy);

static int sj_srv_luna_thunk_dispatch(lua_State *L, int idx)
{
  FL_ROUTE(1,NULL,L,idx);
  SjSrvLunaSlot *slot = &g_srv_luna[idx];
  if (!fl_vm_ok(L)) return slot->orig_thunk(L);
  ++fl_luna_calls;
  global_State *g = G(L);
  TValue *base = L->base;
  TValue *top  = L->top;

  if (top > base && tvisudata(base)) {
    GCudata *ud = udataV(base);
    const GCtab *mt = tabref(ud->metatable);
    if (mt && ud->len >= 0x18u && sj_srv_luna_mt_matches(L, slot, mt)) {
      base=L->base; top=L->top;
      const uint8_t *payload = (const uint8_t *)uddata(ud);
      const void *tag = *(void *const *)(payload + 0x08);
      void *obj = *(void *const *)(payload + 0x00);
      if (tag == (const void *)(g_srv_base + slot->tag_rva) && obj != NULL) {
        GCfunc *fn = curr_func(L);
        if (!isluafunc(fn) && fn->c.nupvalues >= 1u &&
            tvislightud(&fn->c.upvalue[0])) {
          const SjLunaReg *reg = (const SjLunaReg *)lightudV(g, &fn->c.upvalue[0]);
          if (reg && fl_reg_valid(idx,(uintptr_t)reg) && reg->mfunc) {
            uintptr_t reg_rva = (uintptr_t)reg - g_srv_base;
            /* Both the direct bridge and the zero-stack shortcut must decline
               before either path can consume a retired or reused object. */
            if (idx==SJ_WIN64_LUNA_ENTITY && !sj_srv_ent_resolve(obj)) {
              const uint8_t *p=(const uint8_t *)obj;
              const uint8_t *sim=*(const uint8_t *const *)(p+8);
              /* Same-generation GUID reuse must not retire the replacement.
                 A stale generation must first pass the game's own refresh. */
              if (reg_rva==g_srv_luna_fast.ent_retire &&
                  (!sim || *(const uint32_t *)(sim+0x80)==*(const uint32_t *)(p+0x14)))
                return fl_retire_fallback(L,obj,slot->orig_thunk);
              return slot->orig_thunk(L);
            }
            /* The component classes share cComponentProxy. Including Light here
               is essential during cave migration: a pending refresh must
               never be converted to a nil radius by the numeric leaf. */
            if (((idx>=SJ_WIN64_LUNA_TRANSFORM && idx<=SJ_WIN64_LUNA_NETWORK) ||
                 (idx>=SJ_WIN64_LUNA_SOUND && idx<=SJ_WIN64_LUNA_FOLLOWER)) &&
                !sj_srv_comp_resolve(obj))
              return slot->orig_thunk(L);
            ++fl_luna_hits;
            if ((fl_context.process.flags&FL_DIRECT) && g_srv_direct_verified) {
              int count=fl_try_direct(L,idx,reg_rva,obj);
              if (count>=0) { ++fl_direct_calls; return count; }
              base=L->base; top=L->top;
            }

            /* Opt 9 v3: Zero-stack-shift Entity (idx==0) inline fast paths. */
            if (idx == 0) {
              if (reg_rva == g_srv_luna_fast.ent_is_valid) {
                uint8_t *ent = sj_srv_ent_resolve(obj);
                /* Match Win64 cEntityProxy::IsValid: must also check mRetired (ent[0x20c] == 0). */
                setboolV(base, (ent != NULL && ent[0x20c] == 0u) ? 1 : 0);
                L->top = base + 1;
                return 1;
              } else if (reg_rva == g_srv_luna_fast.ent_has_tag &&
                         top == base + 2 && tvisstr(&base[1])) {
                uint8_t *ent = sj_srv_ent_resolve(obj);
                int has = 0;
                if (ent) {
                  const SjMsvcTagSet *ts = (const SjMsvcTagSet *)(ent + 0x150);
                  if (ts->count > 0u) {
                    const GCstr *s = strV(&base[1]);
                    has = sj_srv_tagset_has_tag(ts->data, ts->count,
                                                sj_srv_gcstr_klei_hash(s));
                  }
                }
                setboolV(base, has);
                L->top = base + 1;
                return 1;
              } else if (reg_rva == g_srv_luna_fast.ent_has_any_tag ||
                         reg_rva == g_srv_luna_fast.ent_has_all_tags) {
                int is_all = (reg_rva == g_srv_luna_fast.ent_has_all_tags);
                int nargs = (int)(top - base) - 1;
                if (nargs >= 1) {
                  uint8_t *ent = sj_srv_ent_resolve(obj);
                  if (!ent) {
                    setboolV(base, 0);
                    L->top = base + 1;
                    return 1;
                  }
                  {
                    const SjMsvcTagSet *ts = (const SjMsvcTagSet *)(ent + 0x150);
                    if (nargs == 1 && tvistab(&base[1])) {
                      const GCtab *t = tabV(&base[1]);
                      if (tabref(t->metatable) == NULL && t->hmask == 0u) {
                        uint32_t asz = t->asize, ti;
                        int ok_tbl = 1, res = is_all ? 1 : 0;
                        for (ti = 1u; ti < asz; ti++) {
                          cTValue *v = arrayslot(t, ti);
                          if (tvisnil(v)) break;
                          if (!tvisstr(v)) { ok_tbl = 0; break; }
                          {
                            const GCstr *s = strV(v);
                            int hit = (ts->count > 0u &&
                                       sj_srv_tagset_has_tag(ts->data, ts->count,
                                           sj_srv_gcstr_klei_hash(s)));
                            if (!is_all && hit) { res = 1; break; }
                            if (is_all && !hit) { res = 0; break; }
                          }
                        }
                        if (ok_tbl) {
                          setboolV(base, res);
                          L->top = base + 1;
                          return 1;
                        }
                      }
                    } else {
                      int k, ok_args = 1, res = is_all ? 1 : 0;
                      for (k = 1; k <= nargs; k++) {
                        if (!tvisstr(&base[k])) { ok_args = 0; break; }
                        {
                          const GCstr *s = strV(&base[k]);
                          int hit = (ts->count > 0u &&
                                     sj_srv_tagset_has_tag(ts->data, ts->count,
                                         sj_srv_gcstr_klei_hash(s)));
                          if (!is_all && hit) { res = 1; break; }
                          if (is_all && !hit) { res = 0; break; }
                        }
                      }
                      if (ok_args) {
                        setboolV(base, res);
                        L->top = base + 1;
                        return 1;
                      }
                    }
                  }
                }
              } else if ((reg_rva == g_srv_luna_fast.ent_get_parent ||
                          reg_rva == g_srv_luna_fast.ent_get_platform) && top == base + 1) {
                /* Opt 32 (Wave 12): Zero-stack-shift Entity:GetParent / GetPlatform via cached Ents. */
                uint8_t *ent = sj_srv_ent_resolve(obj);
                if (!ent) {
                  L->top = base;
                  return 0;
                }
                {
                  const uint8_t *target = *(const uint8_t *const *)(ent +
                      (reg_rva == g_srv_luna_fast.ent_get_parent ? 0xa0u : 0xc8u));
                  if (!target) {
                    setnilV(base);
                    L->top = base + 1;
                    return 1;
                  }
                  if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_ents_key_ref == LUA_NOREF, 0))
                    {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
                  const GCtab *ents = sj_current_plain_ents(L, g_srv_ents_key_ref);
                  if (ents) {
                    uint32_t tguid = *(const uint32_t *)(target + 0x08);
                    cTValue *tv = sj_lj_tab_getu32_fast(ents, tguid);
                    if (tv)
                      copyTV(L, base, tv);
                    else
                      setnilV(base);
                    L->top = base + 1;
                    return 1;
                  }
                }
              } else if (reg_rva == g_srv_luna_fast.ent_retire) {
                return fl_retire_fallback(L, obj, slot->orig_thunk);
              }
            } else if (idx == 2 && reg_rva == g_srv_luna_fast.phys_set_cmask) {
              /* Opt 27 (Opt 74D-1): Zero-stack-shift Physics:SetCollisionMask in Luna thunk. */
              typedef void (*phys_setmask_c_fn)(void *comp, uint16_t mask);
              uint8_t *comp = sj_srv_comp_resolve(obj);
              if (comp) {
                uint32_t mask = 0u;
                const TValue *p;
                int all_num = 1;
                for (p = base + 1; p < top; p++) {
                  if (!tvisnumber(p)) {
                    all_num = 0;
                    break;
                  }
                  mask |= (uint32_t)(int64_t)numberVnum(p);
                }
                if (all_num) {
                  ((phys_setmask_c_fn)(g_srv_base + g_srv_rvas->bullet.phys_set_cmask_cpp))(comp, (uint16_t)mask);
                  L->top = base;
                  return 0;
                }
              }
            } else if (idx == 3 && g_srv_anim_col_verified) {
              /* Opt 32 (Wave 12): Zero-stack-shift AnimState colour fast-paths with RGBA dedup! */
              if ((reg_rva == g_srv_luna_fast.anim_set_addcol ||
                   reg_rva == g_srv_luna_fast.anim_set_multcol) &&
                  top == base + 5 &&
                  tvisnumber(&base[1]) && tvisnumber(&base[2]) &&
                  tvisnumber(&base[3]) && tvisnumber(&base[4])) {
                typedef void (*anim_setcol_fn)(void *comp, uint32_t rgba);
                uint8_t *comp = sj_srv_comp_resolve(obj);
                if (comp) {
                  uint32_t rgba = sj_srv_pack_rgba_f4(
                      (float)numberVnum(&base[1]), (float)numberVnum(&base[2]),
                      (float)numberVnum(&base[3]), (float)numberVnum(&base[4]));
                  if (reg_rva == g_srv_luna_fast.anim_set_addcol) {
                    if (*(const uint32_t *)(comp + 0xac) != rgba)
                      ((anim_setcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_addcol))(comp, rgba);
                  } else {
                    if (*(const uint32_t *)(comp + 0xb0) != rgba)
                      ((anim_setcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_set_multcol))(comp, rgba);
                  }
                }
                L->top = base;
                return 0;
              } else if (reg_rva == g_srv_luna_fast.anim_ovr_multcol) {
                typedef void (*anim_ovrcol_fn)(void *comp, const uint32_t *rgba_or_null);
                if (top == base + 1 || (top >= base + 2 && tvisnil(&base[1]))) {
                  uint8_t *comp = sj_srv_comp_resolve(obj);
                  if (comp && (comp[0xe0] & 0x02u) != 0u)
                    ((anim_ovrcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_ovr_multcol))(comp, NULL);
                  L->top = base;
                  return 0;
                } else if (top == base + 5 &&
                           tvisnumber(&base[1]) && tvisnumber(&base[2]) &&
                           tvisnumber(&base[3]) && tvisnumber(&base[4])) {
                  uint8_t *comp = sj_srv_comp_resolve(obj);
                  if (comp) {
                    uint32_t rgba = sj_srv_pack_rgba_f4(
                        (float)numberVnum(&base[1]), (float)numberVnum(&base[2]),
                        (float)numberVnum(&base[3]), (float)numberVnum(&base[4]));
                    if ((comp[0xe0] & 0x02u) == 0u || *(const uint32_t *)(comp + 0xc0) != rgba)
                      ((anim_ovrcol_fn)(g_srv_base + g_srv_rvas->direct.fn_anim_ovr_multcol))(comp, &rgba);
                  }
                  L->top = base;
                  return 0;
                }
              }
            } else if (idx == 6) {
              if (fl_tag_index && (fl_context.process.flags&FL_PROXY) && reg_rva==g_srv_luna_fast.sim_registered &&
                  fl_try_registered_empty(obj,L)) return 1;
              if (reg_rva == g_srv_luna_fast.sim_create_ent) {
                /* Warm Ents/"Entity"/mt_ref caches once per lua_State for Sim:CreateEntity Direct-Bridge. */
                if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_ents_key_ref == LUA_NOREF ||
                                     g_srv_ent_mt_ref == LUA_NOREF, 0))
                  {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
              } else if (reg_rva == g_srv_luna_fast.sim_spawn_prefab) {
                int r_sp = sj_srv_sim_spawn_prefab_luna(obj, L);
                if (r_sp >= 0)
                  return r_sp;
              } else if (reg_rva == g_srv_luna_fast.sim_find_ents && g_srv_entmgr_find != NULL) {
                /* Opt 27 (Opt 74D-1): Zero-stack-shift SimProxy:FindEntities in Luna thunk. */
                int r_fe = sj_srv_sim_find_entities_impl(obj, L, 1);
                if (r_fe >= 0)
                  return r_fe;
              }
            } else if ((fl_context.process.flags&FL_NV) && idx == 27 &&
                       *(const uintptr_t *)obj == (g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_NV_ENTITY].vtbl_rva)) {
              /* Opt 9 v3: Zero-stack-shift net_entity (idx==27) value / set / set_local fast paths. */
              uint8_t *nv = (uint8_t *)obj;
              if (reg_rva == g_srv_luna_fast.nv_ent_value && top == base + 1) {
                uint64_t nid = *(const uint64_t *)(nv + 0x40);
                if (nid == UINT64_MAX) {
                  setnilV(base);
                  L->top = base + 1;
                  return 1;
                }
                if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_ents_key_ref == LUA_NOREF, 0))
                  {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
                const GCtab *ents = sj_current_plain_ents(L, g_srv_ents_key_ref);
                if (ents) {
                  typedef void *(*nm_get_ent_fn)(void *nm, uint64_t netid);
                  void *nm = *(void *const *)(g_srv_base + g_srv_rvas->g_netmgr);
                  uint8_t *ent = nm
                      ? (uint8_t *)((nm_get_ent_fn)(g_srv_base + g_srv_rvas->nv.nm_get_ent_by_netid))(nm, nid)
                      : NULL;
                  if (!ent) {
                    setnilV(base);
                  } else {
                    uint32_t guid = *(const uint32_t *)(ent + 0x08);
                    cTValue *tv = sj_lj_tab_getu32_fast(ents, guid);
                    if (tv && !tvisnil(tv))
                      base[0].u64 = tv->u64;
                    else
                      setnilV(base);
                  }
                  L->top = base + 1;
                  return 1;
                }
              } else if (reg_rva == g_srv_luna_fast.nv_ent_set ||
                         reg_rva == g_srv_luna_fast.nv_ent_set_local) {
                uint64_t nid = UINT64_MAX;
                int resolved = 0;
                if (top == base + 1 || tvisnil(&base[1])) {
                  nid = UINT64_MAX;
                  resolved = 1;
                } else if (tvistab(&base[1])) {
                  if (__builtin_expect(g_srv_lua_cache_g != g || g_srv_entity_lo_ref == LUA_NOREF, 0))
                    {sj_srv_warm_lua_caches(L); base=L->base; top=L->top;}
                  GCstr *key = sj_binding_key(L, g_srv_entity_lo_ref, "entity");
                  if (key) {
                    cTValue *etv = sj_srv_lj_tab_getstr_fast(tabV(&base[1]), key);
                    if (etv && tvisudata(etv)) {
                      GCudata *eud = udataV(etv);
                      if (eud->len >= 0x18u) {
                        const uint8_t *eraw = (const uint8_t *)uddata(eud);
                        if (*(const void *const *)(eraw + 0x08) ==
                            (const void *)(g_srv_base + g_srv_rvas->luna[SJ_WIN64_LUNA_ENTITY].tag_rva)) {
                          void *eproxy = *(void *const *)(eraw + 0x00);
                          if (eproxy) {
                            uint8_t *ent = sj_srv_ent_resolve(eproxy);
                            if (ent) {
                              const uint8_t *nc = *(const uint8_t *const *)(ent + 0x1d0);
                              if (nc)
                                nid = *(const uint64_t *)(nc + 0x28);
                            }
                            resolved = 1;
                          }
                        }
                      }
                    }
                  }
                }
                if (resolved) {
                  if (reg_rva == g_srv_luna_fast.nv_ent_set) {
                    if (*(const uint64_t *)(nv + 0x40) != nid) {
                      *(uint64_t *)(nv + 0x40) = nid;
                      sj_srv_nv_mark_dirty(nv);
                    } else if (nv[0x08] & 0x04u) {
                      sj_srv_nv_mark_dirty(nv);
                    }
                  } else {
                    *(uint64_t *)(nv + 0x40) = nid;
                    if (nv[0x08] != 0x0bu)
                      nv[0x08] |= 0x0cu;
                  }
                  L->top = base;
                  return 0;
                }
              }
            }

            {
              TValue *p = base;
              TValue *end = top - 1;
              while (p < end) {
                *p = *(p + 1);
                p++;
              }
              L->top = end;
              if (fl_tag_index && idx==SJ_WIN64_LUNA_SIM && reg_rva==g_srv_luna_fast.sim_register_tags)
                return fl_observe_registration(obj,L,reg->mfunc);
              return reg->mfunc(obj, L);
            }
          }
        }
      }
    }
  }
  return slot->orig_thunk(L);
}

#define SJ_DEF_SRV_LUNA_THUNK(N) \
  static int sj_srv_luna_thunk_##N(lua_State *L) { return sj_srv_luna_thunk_dispatch(L, N); }
SJ_DEF_SRV_LUNA_THUNK(0)  SJ_DEF_SRV_LUNA_THUNK(1)  SJ_DEF_SRV_LUNA_THUNK(2)  SJ_DEF_SRV_LUNA_THUNK(3)
SJ_DEF_SRV_LUNA_THUNK(4)  SJ_DEF_SRV_LUNA_THUNK(5)  SJ_DEF_SRV_LUNA_THUNK(6)  SJ_DEF_SRV_LUNA_THUNK(7)
SJ_DEF_SRV_LUNA_THUNK(8)  SJ_DEF_SRV_LUNA_THUNK(9)  SJ_DEF_SRV_LUNA_THUNK(10) SJ_DEF_SRV_LUNA_THUNK(11)
SJ_DEF_SRV_LUNA_THUNK(12) SJ_DEF_SRV_LUNA_THUNK(13) SJ_DEF_SRV_LUNA_THUNK(14) SJ_DEF_SRV_LUNA_THUNK(15)
SJ_DEF_SRV_LUNA_THUNK(16) SJ_DEF_SRV_LUNA_THUNK(17) SJ_DEF_SRV_LUNA_THUNK(18) SJ_DEF_SRV_LUNA_THUNK(19)
SJ_DEF_SRV_LUNA_THUNK(20) SJ_DEF_SRV_LUNA_THUNK(21) SJ_DEF_SRV_LUNA_THUNK(22) SJ_DEF_SRV_LUNA_THUNK(23)
SJ_DEF_SRV_LUNA_THUNK(24) SJ_DEF_SRV_LUNA_THUNK(25) SJ_DEF_SRV_LUNA_THUNK(26) SJ_DEF_SRV_LUNA_THUNK(27)
SJ_DEF_SRV_LUNA_THUNK(28) SJ_DEF_SRV_LUNA_THUNK(29) SJ_DEF_SRV_LUNA_THUNK(30) SJ_DEF_SRV_LUNA_THUNK(31)
SJ_DEF_SRV_LUNA_THUNK(32)
#undef SJ_DEF_SRV_LUNA_THUNK

static int sj_srv_install_opt9_luna_thunks(void)
{
  static const uint8_t sig_thunk[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xec, 0x20, 0xba, 0x01, 0x00, 0x00, 0x00, 0x48
  };
  static const lua_CFunction hooks[SJ_SRV_LUNA_NCLASSES] = {
    sj_srv_luna_thunk_0,  sj_srv_luna_thunk_1,  sj_srv_luna_thunk_2,
    sj_srv_luna_thunk_3,  sj_srv_luna_thunk_4,  sj_srv_luna_thunk_5,
    sj_srv_luna_thunk_6,  sj_srv_luna_thunk_7,  sj_srv_luna_thunk_8,
    sj_srv_luna_thunk_9,  sj_srv_luna_thunk_10, sj_srv_luna_thunk_11,
    sj_srv_luna_thunk_12, sj_srv_luna_thunk_13, sj_srv_luna_thunk_14,
    sj_srv_luna_thunk_15, sj_srv_luna_thunk_16, sj_srv_luna_thunk_17,
    sj_srv_luna_thunk_18, sj_srv_luna_thunk_19, sj_srv_luna_thunk_20,
    sj_srv_luna_thunk_21, sj_srv_luna_thunk_22, sj_srv_luna_thunk_23,
    sj_srv_luna_thunk_24, sj_srv_luna_thunk_25, sj_srv_luna_thunk_26,
    sj_srv_luna_thunk_27, sj_srv_luna_thunk_28, sj_srv_luna_thunk_29,
    sj_srv_luna_thunk_30, sj_srv_luna_thunk_31, sj_srv_luna_thunk_32
  };
  static const uint8_t sig_addcol[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x39, 0x91, 0xac, 0x00, 0x00, 0x00, 0x74
  };
  static const uint8_t sig_multcol[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0xd9, 0x39, 0x91, 0xb0, 0x00, 0x00, 0x00, 0x74
  };
  static const uint8_t sig_ovrcol[16] = {
    0x48, 0x83, 0xec, 0x28, 0x48, 0x85, 0xd2, 0x74,
    0x34, 0x44, 0x0f, 0xb6, 0x81, 0xe0, 0x00, 0x00
  };
  int installed = 0, i;

  if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_addcol, sig_addcol, sizeof(sig_addcol), "cAnimState::SetAddColour") &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_multcol, sig_multcol, sizeof(sig_multcol), "cAnimState::SetMultColour") &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_ovr_multcol, sig_ovrcol, sizeof(sig_ovrcol), "cAnimState::OverrideMultColour"))
    g_srv_anim_col_verified = 1;

  for (i = 0; i < SJ_SRV_LUNA_NCLASSES; i++) {
    uintptr_t orig = 0;
    if (sj_srv_install_detour(g_srv_luna[i].thunk_rva, sig_thunk, sizeof(sig_thunk), 10,
                              (uintptr_t)hooks[i], &orig, g_srv_luna[i].class_name)) {
      g_srv_luna[i].orig_thunk = (lua_CFunction)orig;
      installed++;
    }
  }
  return installed;
}

