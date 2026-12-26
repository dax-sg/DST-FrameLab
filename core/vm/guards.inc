/* --- Opt 64A / Opt 61B: Mandatory zero-Lua-reentry safety kernels --- */
typedef void (*sj_srv_phys_upd_act_fn)(void *comp, uint8_t notify_lua);
FL_GLOBAL sj_srv_phys_upd_act_fn g_orig_srv_phys_update_active FL_INIT(NULL);
FL_GLOBAL int g_srv_phys_update_active_hooked FL_INIT(0);
FL_GLOBAL int g_srv_phys_suppress_wake_lua FL_INIT(0);
FL_GLOBAL int g_srv_phys_in_direct_bridge FL_INIT(0);

/* Pinned read-only GC pointers populated outside Direct-Bridge (in
   sj_srv_phys_update_active_hook on normal engine/Lua wakes) so Direct-Bridge
   Physics helpers can prove OnPhysicsWake is a literal no-op with ZERO Lua
   C-API calls and ZERO writes to L! All pinned objects are rooted in
   LUA_REGISTRYINDEX (ABA-proof) and cleared on lua_close / state switch. */
FL_GLOBAL lua_State    *g_srv_pw_ro_L FL_INIT(NULL);
FL_GLOBAL global_State *g_srv_pw_ro_g FL_INIT(NULL);
FL_GLOBAL const GCtab  *g_srv_pw_ro_ents FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_ents FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_onpw FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_comps FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_index FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_under FL_INIT(NULL);
FL_GLOBAL const GCstr  *g_srv_pw_ro_str_metatable FL_INIT(NULL);
FL_GLOBAL const GCstr  *fl_wake_names[3];
FL_GLOBAL const GCfunc *fl_wake_builtins[3];
FL_GLOBAL const void   *g_srv_pw_ro_stock_fn FL_INIT(NULL);
FL_GLOBAL const void   *g_srv_pw_ro_class_idx FL_INIT(NULL);
FL_GLOBAL int           g_srv_pw_ro_stock_bad FL_INIT(0);
FL_GLOBAL int           g_srv_pw_ro_cidx_tries FL_INIT(0);

static void sj_srv_pw_ro_reset(void)
{
  g_srv_pw_ro_L          = NULL;
  g_srv_pw_ro_g          = NULL;
  g_srv_pw_ro_ents       = NULL;
  g_srv_pw_ro_str_ents   = NULL;
  g_srv_pw_ro_str_onpw   = NULL;
  g_srv_pw_ro_str_comps  = NULL;
  g_srv_pw_ro_str_index  = NULL;
  g_srv_pw_ro_str_under  = NULL;
  g_srv_pw_ro_str_metatable = NULL;
  memset(fl_wake_names, 0, sizeof fl_wake_names);
  memset(fl_wake_builtins, 0, sizeof fl_wake_builtins);
  g_srv_pw_ro_stock_fn   = NULL;
  g_srv_pw_ro_class_idx  = NULL;
  g_srv_pw_ro_stock_bad  = 0;
  g_srv_pw_ro_cidx_tries = 0;
}

static void sj_srv_pw_ro_reset_if_g(global_State *g)
{
  if (g_srv_pw_ro_g == g)
    sj_srv_pw_ro_reset();
}

/* Exact Win64 Build 768513 active-state predicate matching
   cPhysicsComponent::UpdateActiveState (srv 0x09a040 / cli 0x0a5850, +0x1d..+0x52). */
SJ_SRV_API int sj_srv_phys_should_be_active(const uint8_t *phys)
{
  const uint8_t *ent;
  if (!phys || phys[FL_PH_ACTIVE] == 0)
    return 0;
  ent = *(const uint8_t *const *)(phys + 0x18);
  if (!ent)
    return 0;
  if (*(const uint16_t *)(phys + FL_PH_WAKE_COUNT) == 0 &&
      ent[0x1c4] != 0 &&
      phys[FL_PH_KEEP_ON_SLEEP] == 0)
    return 0;
  if (*(void *const *)(ent + 0xa0) != NULL)
    return 0;
  return 1;
}

/* Exact Win64 Build 768513 Bullet membership check: btRigidBody::m_broadphaseHandle
   is at body + 0xc8 on MSVC x64 (srv 0x09a040 / cli 0x0a5850, +0x54/+0x81). */
SJ_SRV_API int sj_srv_phys_is_in_world_now(const uint8_t *phys)
{
  const uint8_t *body;
  if (!phys)
    return 0;
  body = *(const uint8_t *const *)(phys + FL_PH_BODY);
  if (!body)
    return 0;
  return (*(void *const *)(body + 0xc8) != NULL) ? 1 : 0;
}

/* Opt 64A / Opt 61B: Exact zero-Lua-reentry decision kernel for Direct-Bridge
   Physics methods that call UpdateActiveState (SetShape / SetActive /
   SetDontRemoveOnSleep).
   Returns:
      0 -> zero Lua callback possible; run directly on IR_CALLXS
      1 -> wake transition with OnPhysicsWake proven no-op; suppress notify_lua
     -1 -> deopt cleanly to Lua C-call so OnPhysicsWake/OnPhysicsSleep runs */
SJ_SRV_API int sj_srv_phys_direct_action_decide(int has_body, int in_world,
                                                int want_after, int notify_lua,
                                                int wake_skip_proven)
{
  if (!has_body)
    return 0; /* UpdateActiveState returns immediately at +0x17. */
  if (want_after) {
    if (in_world)
      return 0; /* Already active -> UpdateActiveState returns at +0x5c. */
    if (!notify_lua)
      return 0; /* notify_lua == 0 -> no Lua call. */
    if (wake_skip_proven)
      return 1; /* OnPhysicsWake proven no-op -> suppress notify_lua! */
    return -1;  /* Fall back to Lua C-call so OnPhysicsWake runs synchronously. */
  } else {
    if (!in_world)
      return 0; /* Already inactive -> UpdateActiveState returns at +0x89. */
    if (!notify_lua)
      return 0; /* notify_lua == 0 -> no Lua call. */
    return -1;  /* Sleep transition -> fall back to Lua C-call for OnPhysicsSleep. */
  }
}

/* Opt 62A: Bounded read-only __index metatable-chain step decision kernel. */
SJ_SRV_API int sj_srv_pw_ro_chain_decide_step(int has_key, int has_mt, int idx_kind,
                                              int depth, int max_depth)
{
  if (has_key)
    return 0; /* Key present -> callback may be defined -> fallback! */
  if (!has_mt)
    return 1; /* No metatable -> guaranteed nil! */
  if (idx_kind == 0)
    return 1; /* Metatable has NO __index (e.g. Class mt = {__call=...}) -> nil! */
  if (depth + 1 >= max_depth)
    return 0; /* Cycle or deep chain -> cannot prove -> fallback! */
  if (idx_kind == 1)
    return 2; /* Follow table __index. */
  if (idx_kind == 2)
    return 3; /* Follow Class(props) __index closure (check "_" + advance to mt). */
  return 0;   /* Unknown __index function/value -> fallback! */
}

static inline int sj_srv_pw_ro_tab_has_key(const GCtab *t, const GCstr *key)
{
  cTValue *tv = sj_srv_lj_tab_getstr_fast(t, key);
  return (tv != NULL && !tvisnil(tv)) ? 1 : 0;
}

/* Bounded read-only __index chain walker matching LuaJIT lj_meta_tget +
   scripts/class.lua:__index (line 28). Returns 1 ONLY when proven that
   t[key] == nil with ZERO Lua API calls and ZERO mutations to L! */
static int sj_srv_pw_ro_chain_lacks_key(const GCtab *t, const GCstr *key, int max_depth)
{
  const GCtab *cur = t;
  int depth;
  if (!cur)
    return 1;
  for (depth = 0; depth < max_depth; depth++) {
    int has_key = sj_srv_pw_ro_tab_has_key(cur, key);
    const GCtab *mt = tabref(cur->metatable);
    cTValue *idx_tv = NULL;
    int idx_kind = 0;
    int step;
    if (mt) {
      if (!g_srv_pw_ro_str_index)
        return 0;
      idx_tv = sj_srv_lj_tab_getstr_fast(mt, g_srv_pw_ro_str_index);
      if (!idx_tv || tvisnil(idx_tv))
        idx_kind = 0;
      else if (tvistab(idx_tv))
        idx_kind = 1;
      else if (tvisfunc(idx_tv) && g_srv_pw_ro_class_idx != NULL &&
               (const void *)funcV(idx_tv) == g_srv_pw_ro_class_idx)
        idx_kind = 2;
      else
        idx_kind = 3;
    }
    step = sj_srv_pw_ro_chain_decide_step(has_key, mt != NULL, idx_kind, depth, max_depth);
    if (step == 1)
      return 1;
    if (step == 0)
      return 0;
    if (step == 2) {
      cur = tabV(idx_tv);
    } else { /* step == 3: Class(props) __index closure: check "_" then getmetatable(cur) */
      cTValue *utv;
      const GCtab *ut;
      if (!g_srv_pw_ro_str_under || !g_srv_pw_ro_str_metatable ||
          sj_srv_pw_ro_tab_has_key(mt, g_srv_pw_ro_str_metatable) ||
          tabref(funcV(idx_tv)->c.env) != tabref(g_srv_pw_ro_L->env))
        return 0;
      utv = sj_srv_lj_tab_getstr_fast(cur, g_srv_pw_ro_str_under);
      if (!utv || !tvistab(utv))
        return 0; /* Missing/non-table "_" would error in __index -> fallback */
      /* An indirect or cyclic property store is not a plain Class(props). */
      ut = tabV(utv);
      if (tabref(ut->metatable) != NULL || sj_srv_pw_ro_tab_has_key(ut, key))
        return 0;
      cur = mt;
    }
  }
  return 0;
}

/* 100% READ-ONLY proof that scripts/mainfunctions.lua:OnPhysicsWake(guid) is a
   literal no-op. Zero Lua C-API calls, zero stack/GC mutations, 100% mod-safe
   (dynamically re-verifies _G.OnPhysicsWake == stock_fn and _G.Ents == ents). */
static int sj_srv_phys_can_skip_wake_readonly(const uint8_t *comp)
{
  const uint8_t *ent, *sim;
  lua_State *L;
  uint32_t guid;
  const GCtab *env, *inst, *comps;
  cTValue *tv;

  if (!comp || !g_srv_pw_ro_L || g_srv_pw_ro_stock_bad ||
      !g_srv_pw_ro_ents || !g_srv_pw_ro_str_onpw ||
      !g_srv_pw_ro_str_comps || !g_srv_pw_ro_stock_fn)
    return 0;
  ent = *(const uint8_t *const *)(comp + 0x18);
  if (!ent) return 0;
  sim = *(const uint8_t *const *)(ent + 0xf0);
  if (!sim) return 0;
  L = *(lua_State *const *)(sim + 0xb0);
  if (L != g_srv_pw_ro_L || L != fl_context.vm.owner || GetCurrentThreadId()!=fl_context.vm.thread)
    return 0;

  env = tabref(L->env);
  if (!env) return 0;
  tv = sj_srv_lj_tab_getstr_fast(env, g_srv_pw_ro_str_onpw);
  if (!tv || !tvisfunc(tv) || (const void *)funcV(tv) != g_srv_pw_ro_stock_fn ||
      tabref(funcV(tv)->c.env) != env || !g_srv_pw_ro_str_ents)
    return 0;
  /* A mod can replace a builtin or the closure environment after warmup. */
  for (int k=0; k<3; ++k) {
    if (!fl_wake_names[k] || !fl_wake_builtins[k]) return 0;
    tv = sj_srv_lj_tab_getstr_fast(env, fl_wake_names[k]);
    if (!tv || !tvisfunc(tv) || funcV(tv) != fl_wake_builtins[k]) return 0;
  }
  if (g_srv_pw_ro_str_ents) {
    cTValue *etv = sj_srv_lj_tab_getstr_fast(env, g_srv_pw_ro_str_ents);
    if (!etv || !tvistab(etv) || tabV(etv) != g_srv_pw_ro_ents)
      return 0;
  }
  if (tabref(g_srv_pw_ro_ents->metatable) != NULL)
    return 0;

  guid = *(const uint32_t *)(ent + 0x08);
  tv = sj_lj_tab_getu32_fast(g_srv_pw_ro_ents, guid);
  if (!tv || tvisnil(tv))
    return 1; /* Ents[guid] == nil -> OnPhysicsWake is a no-op! */
  if (!tvistab(tv))
    return 0;
  inst = tabV(tv);
  if (!sj_srv_pw_ro_chain_lacks_key(inst, g_srv_pw_ro_str_onpw, 6))
    return 0;

  tv = sj_srv_lj_tab_getstr_fast(inst, g_srv_pw_ro_str_comps);
  if (!tv || !tvistab(tv))
    return 0;
  comps = tabV(tv);
  if (tabref(comps->metatable) != NULL)
    return 0;

  /* Single-pass scan over inst.components */
  {
    uint32_t i, asz = comps->asize, hm = comps->hmask;
    if (asz > 0) {
      const TValue *arr = tvref(comps->array);
      for (i = 0; i < asz; i++) {
        if (!tvisnil(&arr[i])) {
          if (!tvistab(&arr[i]) ||
              !sj_srv_pw_ro_chain_lacks_key(tabV(&arr[i]), g_srv_pw_ro_str_onpw, 6))
            return 0;
        }
      }
    }
    if (hm > 0) {
      const Node *nd = noderef(comps->node);
      for (i = 0; i <= hm; i++) {
        if (!tvisnil(&nd[i].val)) {
          if (!tvistab(&nd[i].val) ||
              !sj_srv_pw_ro_chain_lacks_key(tabV(&nd[i].val), g_srv_pw_ro_str_onpw, 6))
            return 0;
        }
      }
    } else {
      const Node *nd = noderef(comps->node);
      if (!tvisnil(&nd[0].val)) {
        if (!tvistab(&nd[0].val) ||
            !sj_srv_pw_ro_chain_lacks_key(tabV(&nd[0].val), g_srv_pw_ro_str_onpw, 6))
          return 0;
      }
    }
  }
  return 1;
}

static int sj_srv_pw_ent_has_func_index_ro(uint32_t guid)
{
  cTValue *tv;
  const GCtab *inst, *comps;
  uint32_t i, asz, hm;
  if (!g_srv_pw_ro_ents || !g_srv_pw_ro_str_comps || !g_srv_pw_ro_str_index)
    return 0;
  if (tabref(g_srv_pw_ro_ents->metatable) != NULL)
    return 0;
  tv = sj_lj_tab_getu32_fast(g_srv_pw_ro_ents, guid);
  if (!tv || !tvistab(tv)) return 0;
  inst = tabV(tv);
  tv = sj_srv_lj_tab_getstr_fast(inst, g_srv_pw_ro_str_comps);
  if (!tv || !tvistab(tv)) return 0;
  comps = tabV(tv);
  if (tabref(comps->metatable) != NULL) return 0;
  asz = comps->asize;
  if (asz > 0) {
    const TValue *arr = tvref(comps->array);
    for (i = 0; i < asz; i++) {
      if (tvistab(&arr[i])) {
        const GCtab *mt = tabref(tabV(&arr[i])->metatable);
        if (mt) {
          cTValue *itv = sj_srv_lj_tab_getstr_fast(mt, g_srv_pw_ro_str_index);
          if (itv && tvisfunc(itv)) return 1;
        }
      }
    }
  }
  hm = comps->hmask;
  {
    const Node *nd = noderef(comps->node);
    for (i = 0; i <= hm; i++) {
      if (tvistab(&nd[i].val)) {
        const GCtab *mt = tabref(tabV(&nd[i].val)->metatable);
        if (mt) {
          cTValue *itv = sj_srv_lj_tab_getstr_fast(mt, g_srv_pw_ro_str_index);
          if (itv && tvisfunc(itv)) return 1;
        }
      }
    }
  }
  return 0;
}

/* Require the stock chunk identity and the line of this supported build.
   A similarly named mod chunk must not qualify as the stock implementation. */
static int fl_stock_chunk(const char *s, const char *name)
{
  if (!s) return 0;
  if (*s=='@') ++s;
  if (!strncmp(s, "scripts/", 8) || !strncmp(s, "scripts\\", 8)) s+=8;
  return strcmp(s, name)==0;
}

static void sj_srv_pw_discover_class_index(lua_State *L, uint32_t guid)
{
  int base_top;
  int comp_checked = 0;

  if (!L || !g_srv_pw_ro_ents || g_srv_pw_ro_class_idx != NULL)
    return;
  if (g_srv_pw_ro_cidx_tries >= 64)
    return;
  g_srv_pw_ro_cidx_tries++;
  if (!lua_checkstack(L, 10))
    return;
  base_top = lua_gettop(L);

  lua_pushliteral(L, "Ents");
  lua_rawget(L, LUA_GLOBALSINDEX);
  if (!lua_istable(L, -1)) {
    lua_settop(L, base_top);
    return;
  }
  if (guid <= (uint32_t)INT32_MAX) {
    lua_rawgeti(L, -1, (int)guid);
  } else {
    lua_pushnumber(L, (lua_Number)guid);
    lua_rawget(L, -2);
  }
  if (!lua_istable(L, -1)) {
    lua_settop(L, base_top);
    return;
  }
  lua_pushliteral(L, "components");
  lua_rawget(L, -2);
  if (!lua_istable(L, -1)) {
    lua_settop(L, base_top);
    return;
  }
  lua_pushnil(L);
  while (comp_checked < 32 && lua_next(L, -2) != 0) {
    comp_checked++;
    if (lua_istable(L, -1) && lua_getmetatable(L, -1)) {
      lua_pushliteral(L, "__index");
      lua_rawget(L, -2);
      if (lua_isfunction(L, -1) && tvisfunc(L->top - 1)) {
        const void *fn_ptr = (const void *)funcV(L->top - 1);
        lua_Debug ar;
        memset(&ar, 0, sizeof(ar));
        lua_pushvalue(L, -1);
        if (lua_getinfo(L, ">S", &ar) &&
            fl_stock_chunk(ar.source, "class.lua") &&
            ar.linedefined == 28) {
          g_srv_pw_ro_class_idx = fn_ptr;
          lua_pushvalue(L, -1);
          (void)luaL_ref(L, LUA_REGISTRYINDEX);
          lua_settop(L, base_top);
          return;
        }
      }
      lua_pop(L, 2); /* __index + mt */
    }
    lua_pop(L, 1); /* value; keep key for lua_next */
  }
  lua_settop(L, base_top);
}

/* Called ONLY outside Direct-Bridge (from sj_srv_phys_update_active_hook right
   before stock UpdateActiveState invokes lua_getfield("OnPhysicsWake")). */
static void sj_srv_pw_ro_try_init(lua_State *L, uint32_t guid)
{
  int top;
  const void *stock_fn = NULL;
  const GCtab *ents_t = NULL;

  if (!L)
    return;
  if (g_srv_pw_ro_L == L) {
    if (!g_srv_pw_ro_stock_bad && g_srv_pw_ro_class_idx == NULL &&
        g_srv_pw_ro_cidx_tries < 64 && sj_srv_pw_ent_has_func_index_ro(guid)) {
      sj_srv_pw_discover_class_index(L, guid);
    }
    return;
  }

  sj_srv_pw_ro_reset();
  if (!lua_checkstack(L, 10))
    return;
  top = lua_gettop(L);

  /* Raw global lookups avoid strict.lua __index errors during early bootstrap. */
  lua_pushliteral(L, "OnPhysicsWake");
  lua_rawget(L, LUA_GLOBALSINDEX);
  if (!lua_isfunction(L, -1) || !tvisfunc(L->top - 1)) {
    lua_settop(L, top);
    return;
  }
  stock_fn = (const void *)funcV(L->top - 1);
  {
    lua_Debug ar;
    memset(&ar, 0, sizeof(ar));
    lua_pushvalue(L, -1);
    if (!lua_getinfo(L, ">S", &ar) ||
        !fl_stock_chunk(ar.source, "mainfunctions.lua") || ar.linedefined != 759) {
      /* Mod replaced _G.OnPhysicsWake -> never skip on this L. */
      g_srv_pw_ro_L = L;
      g_srv_pw_ro_g = G(L);
      g_srv_pw_ro_stock_bad = 1;
      lua_settop(L, top);
      return;
    }
  }

  lua_pushliteral(L, "Ents");
  lua_rawget(L, LUA_GLOBALSINDEX);
  if (!tvistab(L->top - 1)) {
    lua_settop(L, top);
    return;
  }
  ents_t = tabV(L->top - 1);
  if (tabref(ents_t->metatable) != NULL) {
    lua_settop(L, top);
    return;
  }

  /* Pin Ents + stock OnPhysicsWake closure + interned keys in LUA_REGISTRYINDEX
     so GC can never collect or reuse their pointers while L is alive. */
  (void)luaL_ref(L, LUA_REGISTRYINDEX); /* pops Ents */
  (void)luaL_ref(L, LUA_REGISTRYINDEX); /* pops OnPhysicsWake */

  lua_pushliteral(L, "Ents");
  g_srv_pw_ro_str_ents = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "OnPhysicsWake");
  g_srv_pw_ro_str_onpw = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "components");
  g_srv_pw_ro_str_comps = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "__index");
  g_srv_pw_ro_str_index = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "_");
  g_srv_pw_ro_str_under = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  lua_pushliteral(L, "__metatable");
  g_srv_pw_ro_str_metatable = tvisstr(L->top - 1) ? strV(L->top - 1) : NULL;
  (void)luaL_ref(L, LUA_REGISTRYINDEX);

  for (int k=0; k<3; ++k) {
    static const char *const names[] = { "pairs", "rawget", "getmetatable" };
    lua_pushstring(L, names[k]);
    fl_wake_names[k] = strV(L->top - 1);
    lua_pushvalue(L, -1);
    lua_rawget(L, LUA_GLOBALSINDEX);
    if (tvisfunc(L->top - 1) && isffunc(funcV(L->top - 1)))
      fl_wake_builtins[k] = funcV(L->top - 1);
    (void)luaL_ref(L, LUA_REGISTRYINDEX);
    (void)luaL_ref(L, LUA_REGISTRYINDEX);
  }
  g_srv_pw_ro_ents      = ents_t;
  g_srv_pw_ro_stock_fn  = stock_fn;
  g_srv_pw_ro_stock_bad = 0;
  g_srv_pw_ro_L         = L;
  g_srv_pw_ro_g         = G(L);

  lua_settop(L, top);

  if (sj_srv_pw_ent_has_func_index_ro(guid))
    sj_srv_pw_discover_class_index(L, guid);
}

/* Detour on cPhysicsComponent::UpdateActiveState (srv 0x09a040 / cli 0x0a5850):
   1. When g_srv_phys_suppress_wake_lua == 1 (called from guarded Direct-Bridge
      SetActive/SetDontRemoveOnSleep/SetShape after zero-Lua-API proof), passes
      notify_lua = 0 to original so zero Lua re-entry occurs inside IR_CALLXS.
   2. On normal (non-Direct-Bridge) wakes, lazily pins read-only GC pointers once
      per lua_State and fast-skips proven no-op OnPhysicsWake calls (Opt 20A). */
/* Only initialize the cache when the matching LuaJIT2 VM is at rest
   or in a regular Lua/C call. Never enter Lua from a trace, the recorder,
   GC, an exit handler, or a different coroutine. The read-only lookup below
   can still use a previously validated cache. */
static inline int fl_wake_init_allowed(lua_State *L)
{
  const global_State *g = G(L);
  const int32_t state = g->vmstate;
  if (tvref(g->jit_base) != NULL) return 0;
  if (state != ~LJ_VMST_C && state != ~LJ_VMST_INTERP) return 0;
  return gcref(g->cur_L) == NULL || gcref(g->cur_L) == obj2gco(L);
}

static void sj_srv_phys_update_active_hook(void *comp, uint8_t notify_lua)
{
  const uint8_t *p = (const uint8_t *)comp;
  const uint8_t *body;
  int in_bullet, want;
  /* core.vm can replace the state, and may create a transient map generator.
     The native engine must handle unrelated states and other threads itself. */
  if (!fl_context.vm.owner || (fl_context.vm.abi!=1 && fl_context.vm.abi!=2) || GetCurrentThreadId()!=fl_context.vm.thread) {
    g_orig_srv_phys_update_active(comp,notify_lua);
    return;
  }
#if !LJ_HASGCARENA && !defined(FL_UNIT)
  if (fl_context.vm.abi==2) {
    (void)fl_arena_entry(14,comp,NULL,notify_lua);
    return;
  }
#endif

  if (!p) {
    g_orig_srv_phys_update_active(comp, notify_lua);
    return;
  }
  body = *(const uint8_t *const *)(p + FL_PH_BODY);
  if (!body)
    return;

  in_bullet = (*(void *const *)(body + 0xc8) != NULL);
  want      = sj_srv_phys_should_be_active(p);

  if (want) {
    if (in_bullet)
      return;
    if (notify_lua) {
      if (g_srv_phys_suppress_wake_lua) {
        notify_lua = 0u;
      } else if (!g_srv_phys_in_direct_bridge) {
        const uint8_t *ent = *(const uint8_t *const *)(p + 0x18);
        if (ent) {
          const uint8_t *sim = *(const uint8_t *const *)(ent + 0xf0);
          lua_State *L = sim ? *(lua_State *const *)(sim + 0xb0) : NULL;
          if (L && L==fl_context.vm.owner) {
            uint32_t guid = *(const uint32_t *)(ent + 0x08);
            if (fl_wake_init_allowed(L))
              sj_srv_pw_ro_try_init(L, guid);
            if (sj_srv_phys_can_skip_wake_readonly(p))
              notify_lua = 0u;
          }
        }
      }
    }
    g_orig_srv_phys_update_active(comp, notify_lua);
  } else {
    if (!in_bullet)
      return;
    g_orig_srv_phys_update_active(comp, notify_lua);
  }
}

static int sj_srv_install_phys_update_active(void)
{
#if FL_ABI_ORIGINAL
  /* Exact 23B prologue of cPhysicsComponent::UpdateActiveState (srv 0x09a040 /
     cli 0x0a5850): mov [rsp+8],rbx (5B); push rdi; sub rsp,0x20; mov rdi,rcx;
     mov rcx,[rcx+0x78]; movzx ebx,dl; test rcx,rcx. Stolen prefix = 5B (0 RIP-rel). */
  static const uint8_t sig_phys_upd_act[23] = {
#else
  /* The first instruction saves RBX. Verify the extended body pointer load and NULL check as well. */
  static const uint8_t sig_phys_upd_act[26] = {
#endif
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
#if FL_ABI_ORIGINAL
    0xec, 0x20, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x49,
    0x78, 0x0f, 0xb6, 0xda, 0x48, 0x85, 0xc9
#else
    0xec, 0x20, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0x89,
    0xb8, 0x00, 0x00, 0x00, 0x0f, 0xb6, 0xda, 0x48,
    0x85, 0xc9
#endif
  };
  uintptr_t orig_upd = 0;

  if (!sj_srv_install_detour(g_srv_rvas->bullet.phys_update_active,
                             sig_phys_upd_act, sizeof(sig_phys_upd_act), 5,
                             (uintptr_t)sj_srv_phys_update_active_hook,
                             &orig_upd, "cPhys::UpdateActiveState")) {
    return 0;
  }
  g_orig_srv_phys_update_active = (sj_srv_phys_upd_act_fn)orig_upd;
  g_srv_phys_update_active_hooked = 1;
  return 1;
}

SJ_SRV_API int sj_srv_dir_setpos_is_leaf_safe(int ent_registered, int em_sleep_on,
                                              int has_parent, float dx, float dy, float dz,
                                              int has_phys, int phys_in_bullet,
                                              int phys_want_active, int phys_body_flag0)
{
  if (ent_registered && em_sleep_on) {
    float dsq;
    if (has_parent)
      return 0;
    dsq = dx * dx + dy * dy + dz * dz;
    if (!(dsq <= 1.0f))
      return 0; /* > 1.0f or NaN -> could invoke OnEntityWake/OnEntitySleep */
  }
  if (has_phys && phys_in_bullet && !phys_want_active && phys_body_flag0)
    return 0; /* CheckActive -> OnPhysicsSleep */
  return 1;
}

SJ_SRV_API int sj_srv_phys_vel_is_leaf_safe(int has_waker, int waker_enabled)
{
  return (!has_waker || !waker_enabled) ? 1 : 0;
}

static inline int sj_srv_phys_vel_safe(const uint8_t *phys)
{
  const uint8_t *waker = *(const uint8_t *const *)(phys + FL_PH_WAKER);
  return sj_srv_phys_vel_is_leaf_safe(waker != NULL, waker ? (waker[0x50] != 0) : 0);
}

/* Win64 safety checks adapted from StarveJIT v1.1.6 and v1.1.7 (MIT). */
SJ_SRV_API int sj_srv_dir_setpos_is_leaf_safe_v2(int ent_registered, int em_sleep_on,
                                                 int has_parent, int has_platform_children,
                                                 float dx, float dy, float dz,
                                                 int has_phys, int phys_in_bullet,
                                                 int phys_want_active, int phys_body_flag0)
{
  if (has_platform_children)
    return 0; /* UpdateEntityPosition -> platform children OffsetPosition -> OnPhysicsSleep */
  return sj_srv_dir_setpos_is_leaf_safe(ent_registered, em_sleep_on, has_parent,
                                        dx, dy, dz, has_phys, phys_in_bullet,
                                        phys_want_active, phys_body_flag0);
}

static inline int sj_srv_ent_subtree_has_plat_children(const uint8_t *ent)
{
  void *const *cbeg = *(void *const *const *)(ent + 0x88);
  void *const *cend = *(void *const *const *)(ent + 0x90);
  if (cbeg == cend) return 0;
  if (!cbeg || !cend || (uintptr_t)cend < (uintptr_t)cbeg ||
      ((uintptr_t)cend - (uintptr_t)cbeg) % sizeof(void *) != 0)
    return 1;
  while (cbeg != cend) {
    const uint8_t *ch = (const uint8_t *)(*cbeg++);
    if (!ch) continue;
    /* UpdateEntityPosition helper (srv 0x117690 / cli 0x124730) recurses into
       mChildren (+0x88/+0x90) and loops each child's mPlatformChildren (+0xb0/+0xb8). */
    if (*(void *const *)(ch + 0xb0) != *(void *const *)(ch + 0xb8) ||
        *(void *const *)(ch + 0x88) != *(void *const *)(ch + 0x90))
      return 1;
  }
  return 0;
}

static inline int sj_srv_setpos_safe(const uint8_t *tr, const uint8_t *phys,
                                     float nx, float ny, float nz)
{
  const uint8_t *ent = tr ? *(const uint8_t *const *)(tr + 0x18) : NULL;
  const uint8_t *sim, *em;
  int ent_reg = 0, em_sleep = 0, has_parent = 0, has_plat_children = 0;
  float dx = 0.0f, dy = 0.0f, dz = 0.0f;
  int has_phys = 0, in_bullet = 0, want_active = 1, body_flag0 = 0;

  if (fl_transform_has_followers(ent)) return 0;
  /* STARVEJIT-31: UpdateEntityPosition (srv 0x117810 / cli 0x1248b0) -> helper
     (srv 0x117690 / cli 0x124730) loops platform children [ent+0xb0..ent+0xb8]
     even when delta_sq <= 1.0f -> cPhysicsComponent::OffsetPosition ->
     UpdateActiveState -> lua_pcall("OnPhysicsSleep"). */
  if (*(void *const *)(ent + 0xb0) != *(void *const *)(ent + 0xb8))
    return 0;
  ent_reg = (ent[0x1c9] != 0);
  if (ent_reg && sj_srv_ent_subtree_has_plat_children(ent))
    has_plat_children = 1;
  sim = *(const uint8_t *const *)(ent + 0xf0);
  em  = sim ? *(const uint8_t *const *)(sim + 0x78) : NULL;
  em_sleep = em ? (em[FL_EM_SLEEP] != 0) : 1;
  has_parent = (*(void *const *)(ent + 0xa0) != NULL);
  /* StarveJIT 1.2.4 (MIT), STARVEJIT-63. Detaching a parent can leave
     local and world positions different. The sleep test uses world space. */
  dx = nx - *(const float *)(tr + 0x50);
  dy = ny - *(const float *)(tr + 0x54);
  dz = nz - *(const float *)(tr + 0x58);

  if (phys) {
    const uint8_t *body = *(const uint8_t *const *)(phys + FL_PH_BODY);
    has_phys = 1;
    if (body) {
      in_bullet = (*(void *const *)(body + 0xc8) != NULL);
      body_flag0 = ((body[0xe8] & 1u) != 0);
      want_active = (phys[FL_PH_ACTIVE] != 0) &&
                    ((*(const uint16_t *)(phys + FL_PH_WAKE_COUNT) != 0) ||
                     (ent[0x1c4] == 0) ||
                     (phys[FL_PH_KEEP_ON_SLEEP] != 0)) &&
                    !has_parent;
    }
  }
  return sj_srv_dir_setpos_is_leaf_safe_v2(ent_reg, em_sleep, has_parent,
                                           has_plat_children, dx, dy, dz,
                                           has_phys, in_bullet, want_active, body_flag0);
}

/* v1.1.7 (Verifier #3): Mandatory leaf-C zero-Lua-reentry guard for
   Transform:SetRotation (srv 0x089930 / cli 0x094de0) and SetFacingModel
   (srv 0x08a140 / cli 0x095590 -> SetRotation).
   Three Lua re-entry paths exist inside cTransformComponent::SetRotation:
     1. ent->mPlatformChildren [ent+0xb0..ent+0xb8] non-empty ->
        cPhysicsComponent::OffsetPosition -> UpdateActiveState -> OnPhysicsSleep
     2. ent->mPlatformChildren [ent+0xb0..ent+0xb8] non-empty ->
        cTransformComponent::OffsetPosition -> UpdateEntityPosition -> OnEntityWake/Sleep
     3. ent's cPhysicsComponent (cached at tr+0x28) -> cPhysicsComponent::SetRotation ->
        WakePhysicsWaker (srv 0x09acb0 / cli 0x0a65d0) -> cPhysicsWaker -> OnPhysicsWake
        (only when phys->mWaker [phys+FL_PH_WAKER] != NULL && waker->mEnabled [waker+0x50] != 0).
   Safe entities (empty mPlatformChildren and no enabled cPhysicsWaker) stay on
   the fast Direct-Bridge leaf path with zero FP overhead. */
SJ_SRV_API int sj_srv_dir_setrot_is_leaf_safe(int has_platform_children,
                                              int has_phys,
                                              int phys_vel_safe)
{
  if (has_platform_children)
    return 0;
  if (has_phys && !phys_vel_safe)
    return 0;
  return 1;
}

static inline int sj_srv_setrot_safe(const uint8_t *tr)
{
  const uint8_t *ent = tr ? *(const uint8_t *const *)(tr + 0x18) : NULL;
  const uint8_t *phys;
  int has_plat_children, has_phys, vel_safe;
  if (fl_transform_has_followers(ent)) return 0;
  has_plat_children = (*(void *const *)(ent + 0xb0) != *(void *const *)(ent + 0xb8)) ? 1 : 0;
  phys = *(const uint8_t *const *)(tr + 0x28);
  has_phys = (phys != NULL) ? 1 : 0;
  vel_safe = phys ? sj_srv_phys_vel_safe(phys) : 1;
  return sj_srv_dir_setrot_is_leaf_safe(has_plat_children, has_phys, vel_safe);
}

/* --- Opt 16 shared scalar NetVar apply kernels --- */
SJ_SRV_API int sj_srv_nv_apply_f32(uint8_t *nv, float v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    *(float *)(nv + 0x40) = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (*(float *)(nv + 0x40) != v) {
    *(float *)(nv + 0x40) = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

SJ_SRV_API int sj_srv_nv_apply_u8(uint8_t *nv, uint8_t v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    nv[0x40] = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (nv[0x40] != v) {
    nv[0x40] = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

SJ_SRV_API int sj_srv_nv_apply_u16(uint8_t *nv, uint16_t v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    *(uint16_t *)(nv + 0x40) = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (*(uint16_t *)(nv + 0x40) != v) {
    *(uint16_t *)(nv + 0x40) = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

SJ_SRV_API int sj_srv_nv_apply_u32(uint8_t *nv, uint32_t v, int is_local)
{
  if (is_local) {
    uint8_t fl = nv[0x08];
    *(uint32_t *)(nv + 0x40) = v;
    if (fl != 0x0bu)
      nv[0x08] = (uint8_t)(fl | 0x0cu);
    return 0;
  }
  if (*(uint32_t *)(nv + 0x40) != v) {
    *(uint32_t *)(nv + 0x40) = v;
    return 1;
  }
  return (nv[0x08] & 0x04u) ? 1 : 0;
}

static inline void sj_srv_nv_mark_dirty(void *nv)
{
  typedef void (*nv_dirty_fn)(void *nv);
  ((nv_dirty_fn)(g_srv_base + g_srv_rvas->nv.mark_dirty))(nv);
}

