/* Opt 8: SimProxy::FindEntities fast path (eliminates Klei's dead 2nd query
   0x1159c0 + uses the active VM table layout for O(N) C-side table build). */
typedef struct SjHashedStr {
  uint32_t hash;
  uint32_t pad;
  void    *str_ptr;
} SjHashedStr;

typedef void    (*srv_tagset_ctor_fn)(SjMsvcTagSet *ts);
typedef void    (*srv_tagset_dtor_fn)(SjMsvcTagSet *ts);
typedef uint8_t (*srv_tagset_has_fn)(const SjMsvcTagSet *ts, const SjHashedStr *hs);
typedef void    (*srv_tagset_add_fn)(SjMsvcTagSet *ts, const SjHashedStr *hs);
typedef void    (*srv_parse_tags_fn)(lua_State *L, SjMsvcTagSet *ts);
typedef void    (*srv_vec_reserve_fn)(SjMsvcPtrVec *vec, size_t cap);
typedef void    (*srv_klei_free_fn)(void *ptr);
typedef void    (*srv_entmgr_find_fn)(void *em, const float *pos, float radius,
                                      const SjMsvcTagSet *must,
                                      const SjMsvcTagSet *cant,
                                      const SjMsvcTagSet *oneof,
                                      SjMsvcPtrVec *out_vec);

FL_GLOBAL srv_tagset_ctor_fn g_srv_tagset_ctor FL_INIT(NULL);
FL_GLOBAL srv_tagset_dtor_fn g_srv_tagset_dtor FL_INIT(NULL);
FL_GLOBAL srv_tagset_has_fn  g_srv_tagset_has FL_INIT(NULL);
FL_GLOBAL srv_tagset_add_fn  g_srv_tagset_add FL_INIT(NULL);
FL_GLOBAL srv_parse_tags_fn  g_srv_parse_tags FL_INIT(NULL);
FL_GLOBAL srv_vec_reserve_fn g_srv_vec_reserve FL_INIT(NULL);
FL_GLOBAL srv_klei_free_fn   g_srv_klei_free FL_INIT(NULL);
FL_GLOBAL srv_entmgr_find_fn g_srv_entmgr_find FL_INIT(NULL);

/* Keep only registry indices. Resolve against the calling thread's globals
   on every access, including after a mod replaces Ents or its metatable. */
FL_GLOBAL global_State *g_srv_lua_cache_g FL_INIT(NULL);
FL_GLOBAL int g_srv_ents_key_ref FL_INIT(LUA_NOREF);
FL_GLOBAL int g_srv_entity_lo_ref FL_INIT(LUA_NOREF); /* net_entity:set(inst) */
FL_GLOBAL int g_srv_entity_hi_ref FL_INIT(LUA_NOREF); /* Sim:CreateEntity */
FL_GLOBAL int g_srv_ent_mt_ref FL_INIT(LUA_NOREF);
FL_GLOBAL int g_srv_spawn_prefab_ok FL_INIT(0);

/* Opt 8 v5 + Opt 26 + Opt 27: Fast Lua tag-table extractor (zero Lua C-API).
   Returns >= 0 tag count if parsed directly (metatable-free pure-string array
   or nil), or -1 to fall back cleanly to stock ParseTagTable. */
static int sj_srv_fe_parse_tag_tv(const TValue *tv, uint32_t *out, int max_n)
{
  const GCtab *t;
  uint32_t asz, i;
  int cnt = 0;

  if (tvisnil(tv))
    return 0;
  if (!tvistab(tv))
    return -1;
  t = tabV(tv);
  if (tabref(t->metatable) != NULL || t->hmask > 0u)
    return -1;
  asz = t->asize;
  for (i = 1u; i < asz; i++) {
    cTValue *v = arrayslot(t, i);
    if (tvisnil(v)) {
      while(++i<asz) if (!tvisnil(arrayslot(t,i))) return -1;
      break;
    }
#if FL_ROLE_CLIENT
    if (!tvisstr(v) || cnt >= max_n || memchr(strVdata(v),0,strV(v)->len))
      return -1;
    {
      const GCstr *s = strV(v);
      out[cnt++] = sj_srv_gcstr_klei_hash(s);
    }
  }
  return cnt;
}

#include "../native/registered.inc"
#if FL_ROLE_CLIENT
#include "../../client/src/client_order.inc"
#else
#include "../../server/src/client_order.inc"
#endif
#else
    if (!tvisstr(v) || cnt >= max_n || !fl_checked_tag(strV(v),out+cnt))
      return -1;
    ++cnt;
  }
  return cnt;
}

/* Read the live Ents table only after result allocation. On the ordinary
 * number-mode VM the encoding of every strictly positive uint32 is unique.
 * Preserve the numeric-zero fallback, including -0, and follow collisions. */
static inline void fl_read_guid(const GCtab *et,TValue *out,uint32_t id) {
  if (id<et->asize) {
    out->u64=arrayslot(et,id)->u64;
  } else if(id) {
    TValue key;
    key.n=(lua_Number)id;
    const Node *slot=hashnum(et,&key);
    while(slot && slot->key.u64!=key.u64)slot=nextnode(slot);
    if(slot)out->u64=slot->val.u64;
    else setnilV(out);
  } else {
    cTValue *v=sj_lj_tab_getu32_fast(et,0);
    if(v)out->u64=v->u64;else setnilV(out);
  }
}
static inline void fl_gather_items(const GCtab *et,TValue *arr,const SjSrvFindEntItem *items,size_t n)
{
  size_t i=0;
  const uint32_t asize=et->asize;
  const TValue *values=tvref(et->array);
  /* A dense prefix can be copied in independent groups with a single
   * branch. Use unsigned comparisons for high GUIDs. Fall through at
   * the first group containing a possible hash key. */
  if(asize && n>=8u) {
    for(;i+4u<=n;i+=4u) {
      uint32_t a=items[i].guid,b=items[i+1].guid,c=items[i+2].guid,d=items[i+3].guid;
      if(a>=asize || b>=asize || c>=asize || d>=asize)break;
      arr[i+1].u64=values[a].u64;
      arr[i+2].u64=values[b].u64;
      arr[i+3].u64=values[c].u64;
      arr[i+4].u64=values[d].u64;
    }
  }
  for(;i<n;i++)fl_read_guid(et,arr+i+1,items[i].guid);
}

#include "../native/registered.inc"
#endif /* FL_ROLE_CLIENT */
#include "repeat.inc"
FL_GLOBAL int (*fl_stock_find)(void*,lua_State*);
/* Only the engine allocator owns this vector and its tag sets. No
 * result table allocation (including an empty result) needs them. */
static inline void fl_end_native_query(SjMsvcPtrVec *result,SjMsvcTagSet *oneof,
                                       SjMsvcTagSet *cant,SjMsvcTagSet *must) {
  if(result->begin)g_srv_klei_free(result->begin);
  g_srv_tagset_dtor(oneof);
  g_srv_tagset_dtor(cant);
  g_srv_tagset_dtor(must);
}
static int sj_srv_sim_find_entities_impl(void *sim_proxy, lua_State *L, int arg_base)
{
  ++fl_find_calls;
  int original_order=0, observe_order=0;
  FlRepeatKey request;
#if !FL_ROLE_CLIENT
  size_t initial_capacity=20u;
#endif /* FL_ROLE_CLIENT */
  TValue *base = L->base;
  int nargs = (int)(L->top - base) - arg_base;
  void *sim = sim_proxy ? *(void **)sim_proxy : NULL;
  void *em  = sim ? *(void **)((uint8_t *)sim + 0x78) : NULL;

#if FL_ROLE_CLIENT
  /* Fast zero-alloc FindEntities v5 path: direct TValue coords + tag tables +
     column-wise SpatialHash scan (64-bit Bloom + 64-slot packed snapshot cache) +
     LSD radix sort + 8-ahead prefetched direct Ents gather! */
#else
  /* Direct coordinates and tags, conservative cell filtering, ordered
     gather from the live Ents table. Result allocation remains in Lua. */
#endif /* FL_ROLE_CLIENT */
  if (nargs>=4) {
    for(int arg=0;arg<4;arg++) {
      cTValue *v=base+arg_base+arg;
      if(!tvisnumber(v) || !isfinite(numberVnum(v)) || fabs(numberVnum(v))>1000000. ||
         (arg==3 && numberVnum(v)<0))
        return arg_base?-1:fl_stock_find(sim_proxy,L);
    }
  }
  if (em && nargs >= 4 && nargs <= 7 &&
      tvisnumber(&base[arg_base + 0]) &&
      tvisnumber(&base[arg_base + 1]) &&
      tvisnumber(&base[arg_base + 2]) &&
      tvisnumber(&base[arg_base + 3])) {
    uint32_t must_b[32], cant_b[33], oneof_b[32];
    int n_must = 0, n_cant = 0, n_oneof = 0;
    int parse_ok = 1;
    if (nargs >= 5) {
      n_must = sj_srv_fe_parse_tag_tv(&base[arg_base + 4], must_b, 32);
      if (n_must < 0) parse_ok = 0;
    }
    if (parse_ok && nargs >= 6) {
      n_cant = sj_srv_fe_parse_tag_tv(&base[arg_base + 5], cant_b, 32);
      if (n_cant < 0) parse_ok = 0;
    }
    if (parse_ok && nargs >= 7) {
      n_oneof = sj_srv_fe_parse_tag_tv(&base[arg_base + 6], oneof_b, 32);
      if (n_oneof < 0) parse_ok = 0;
    }
    if (parse_ok) {
      const uint8_t *sh = *(const uint8_t *const *)((const uint8_t *)em + FL_EM_GRID);
      if (sh) {
        float qx = (float)numberVnum(&base[arg_base + 0]);
        float qy = (float)numberVnum(&base[arg_base + 1]);
        float qz = (float)numberVnum(&base[arg_base + 2]);
        float rad = (float)numberVnum(&base[arg_base + 3]);
        const SjMsvcSpatialCell *cbeg = *(const SjMsvcSpatialCell *const *)(sh + 0x08);
        const SjMsvcSpatialCell *cend = *(const SjMsvcSpatialCell *const *)(sh + 0x10);
        float cell_sz = *(const float *)(sh + 0x38);
        if (!(cell_sz>0.f) || !isfinite(cell_sz) ||
            (cell_sz<1.f && !fl_grid_bounds((qx-rad)/cell_sz,(qz-rad)/cell_sz,
                                           (qx+rad)/cell_sz,(qz+rad)/cell_sz)))
          return arg_base?-1:fl_stock_find(sim_proxy,L);
        int has_cls = 0, k;
        for (k = 0; k < n_must; k++)  if (must_b[k]  == 0x321a0c13u) { has_cls = 1; break; }
        for (k = 0; !has_cls && k < n_oneof; k++) if (oneof_b[k] == 0x321a0c13u) { has_cls = 1; break; }
        if (!has_cls)
          cant_b[n_cant++] = 0x321a0c13u;

        {
          uint32_t shape=fl_query_shape(qx,qy,qz,rad,must_b,n_must,cant_b,n_cant,oneof_b,n_oneof);
#define FL_RANK_KEY() fl_rank_key(&request,sim,em,sh,qx,qy,qz,rad,cell_sz,shape,\
                     must_b,n_must,cant_b,n_cant,oneof_b,n_oneof)
          if(fl_space.repeat.ready==2 && fl_space.repeat.key.shape==shape &&
             g_srv_lua_cache_g==G(L) && FL_RANK_KEY() &&
             fl_try_ordered(L,arg_base,&request,cbeg,cend))return 1;
#if FL_ROLE_CLIENT
          if (fl_prefer_engine(shape)) {
#else
          if (fl_prefer_engine(shape,&initial_capacity)) {
#endif /* FL_ROLE_CLIENT */
            observe_order=g_srv_lua_cache_g==G(L) && FL_RANK_KEY();
            original_order=1;
            ++fl_order_native;
            goto engine_scan;
          }
          SjSrvFindEntItem stack_items[SJ_SRV_FE_CELL_SNAP_MAX_ENT];
          SjSrvFindEntItem *items = stack_items;
          size_t cap = sizeof(stack_items) / sizeof(stack_items[0]);
          size_t n = sj_srv_fe_scan_cells_raw(cbeg, cend, cell_sz, qx, qy, qz, rad,
                                              n_must  ? must_b  : NULL, (uint32_t)n_must,
                                              n_cant  ? cant_b  : NULL, (uint32_t)n_cant,
                                              n_oneof ? oneof_b : NULL, (uint32_t)n_oneof,
                                              items, cap);
          if (n > cap) {
            items = (SjSrvFindEntItem *)malloc(n * sizeof(SjSrvFindEntItem));
            if (items) {
              cap = n;
              n = sj_srv_fe_scan_cells_raw(cbeg, cend, cell_sz, qx, qy, qz, rad,
                                           n_must  ? must_b  : NULL, (uint32_t)n_must,
                                           n_cant  ? cant_b  : NULL, (uint32_t)n_cant,
                                           n_oneof ? oneof_b : NULL, (uint32_t)n_oneof,
                                           items, cap);
              if (n > cap) {
                free(items);
                goto engine_scan;
              }
            } else {
              goto engine_scan;
            }
          }

          if (n > 1u) {
            sj_srv_find_ent_radix_sort(items, n);
            if (fl_needs_game_order(items,n)) {
#if FL_ROLE_CLIENT
              fl_note_ambiguity(shape);
#else
              fl_note_ambiguity(shape,n);
              initial_capacity=fl_order_capacity(n);
#endif /* FL_ROLE_CLIENT */
              if (items != stack_items) free(items);
              observe_order=n>=FL_REPLAY_MIN && n<=FL_REPLAY_MAX && g_srv_lua_cache_g==G(L) && FL_RANK_KEY();
#undef FL_RANK_KEY
              original_order=1;
              ++fl_order_native;
              goto engine_scan;
            }
          }

          {
#if !FL_ROLE_CLIENT
            fl_note_clear_order(shape);
#endif /* FL_ROLE_CLIENT */
            global_State *g = G(L);
            const GCtab *et;
            int built = 0;
            if (n == 0u) {
              lua_createtable(L, 0, 0);
              built = 1;
            } else if (g_srv_lua_cache_g == g && n <= 65536u &&
                       (et = sj_current_plain_ents(L, g_srv_ents_key_ref)) != NULL) {
              sj_guid_new_result(L, et, (int)n);
              {
                GCtab *out_t = tabV(L->top - 1);
                if (out_t && out_t->asize > (uint32_t)n && !fl_requires_barrier(G(L), obj2gco(out_t))) {
                  TValue *arr = tvref(out_t->array);
#if FL_ROLE_CLIENT
                  size_t i;
                  for (i = 0u; i < n; i++) {
                    uint32_t guid = items[i].guid;
                    cTValue *value = sj_lj_tab_getu32_fast(et, guid);
                    if (value)
                      arr[i + 1u].u64 = value->u64;
                    else
                      setnilV(&arr[i + 1u]);
                  }
#else
                  fl_gather_items(et,arr,items,n);
#endif /* FL_ROLE_CLIENT */
                  built = 1;
                } else {
                  lua_pop(L, 1);
                }
              }
            }
            if (!built) {
              int ents_idx;
              size_t i;
              lua_getfield(L, LUA_GLOBALSINDEX, "Ents");
              ents_idx = lua_gettop(L);
              lua_createtable(L, (int)n, 0);
              for (i = 0u; i < n; i++) {
                lua_rawgeti(L, ents_idx, (int)items[i].guid);
                lua_rawseti(L, -2, (int)(i + 1u));
              }
              lua_remove(L, ents_idx);
            }
          }
          if (items != stack_items)
            free(items);
#if FL_ROLE_CLIENT
          ++fl_find_fast_results;
#endif /* FL_ROLE_CLIENT */
          if (arg_base != 0) {
            /* Zero-stack-shift return for Luna<SimProxy>::thunk! */
            TValue *res_tv = L->top - 1;
            L->base[0].u64 = res_tv->u64;
            L->top = L->base + 1;
          }
          return 1;
        }
      }
    }
  }

engine_scan:
#if FL_ROLE_CLIENT
  /* WildRender's node pool also owns global operator new/delete. Keep
     the self-contained query above. On a miss, let the stock method own
     the WHOLE slow query, including its vector and tag-set lifetimes.
     Return -1 for an unshifted Luna call before touching its Lua stack. */
  if (fl_context.process.compat&FL_COMPAT_WILD) {
    if (arg_base) return -1;
    ++fl_find_stock_results;
    return fl_stock_find(sim_proxy,L);
  }
#endif /* FL_ROLE_CLIENT */
  /* Arguments already validated on the tie path include the Lua self value.
     Unsupported arguments still enter through the normal shifted thunk. */
  if (arg_base != 0 && !original_order)
    return -1;

  {
    SjMsvcTagSet must_ts, cant_ts, oneof_ts;
    SjMsvcPtrVec results;
    float pos[3];
    float radius;
    SjHashedStr inlimbo_hs;

    g_srv_tagset_ctor(&must_ts);
    g_srv_tagset_ctor(&cant_ts);
    g_srv_tagset_ctor(&oneof_ts);

    pos[2] = (float)luaL_checknumber(L, arg_base+3);
    pos[1] = (float)luaL_checknumber(L, arg_base+2);
    pos[0] = (float)luaL_checknumber(L, arg_base+1);
    radius = (float)luaL_checknumber(L, arg_base+4);

    if (nargs >= 5) {
      lua_pushvalue(L, arg_base+5);
      g_srv_parse_tags(L, &must_ts);
    }
    if (nargs >= 6) {
      lua_pushvalue(L, arg_base+6);
      g_srv_parse_tags(L, &cant_ts);
    }
    if (nargs >= 7) {
      lua_pushvalue(L, arg_base+7);
      g_srv_parse_tags(L, &oneof_ts);
    }

    inlimbo_hs.hash = 0x321a0c13U;
    inlimbo_hs.pad = 0;
    inlimbo_hs.str_ptr = NULL;
    if (!g_srv_tagset_has(&must_ts, &inlimbo_hs) &&
        !g_srv_tagset_has(&oneof_ts, &inlimbo_hs)) {
      g_srv_tagset_add(&cant_ts, &inlimbo_hs);
    }

    memset(&results, 0, sizeof(results));
#if FL_ROLE_CLIENT
    g_srv_vec_reserve(&results, 20);
#else
    g_srv_vec_reserve(&results,initial_capacity);
#endif /* FL_ROLE_CLIENT */

    g_srv_entmgr_find(em, pos, radius,
                      must_ts.count  > 0 ? &must_ts  : NULL,
                      cant_ts.count  > 0 ? &cant_ts  : NULL,
                      oneof_ts.count > 0 ? &oneof_ts : NULL,
                      &results);

    {
      size_t n = (results.end > results.begin) ? (size_t)(results.end - results.begin) : 0;
      uint32_t local_ids[FL_REPLAY_MAX];
      uint32_t *ids=local_ids;
      if (n>FL_REPLAY_MAX && (n>65536 || !(ids=(uint32_t*)malloc(n*sizeof(*ids))))) {
        fl_end_native_query(&results,&oneof_ts,&cant_ts,&must_ts);
        return arg_base ? -1 : fl_stock_find(sim_proxy,L);
      }
      for(size_t i=0;i<n;i++) {
        const uint8_t *ent=(const uint8_t*)results.begin[i];
        if(i+8u<n) __builtin_prefetch(results.begin[i+8u],0,1);
        ids[i]=*(const uint32_t*)(ent+8);
      }
      if(observe_order && n>=FL_REPLAY_MIN && n<=FL_REPLAY_MAX &&
         request.generation==fl_space.generation && request.epoch==fl_space.epoch &&
         sj_current_plain_ents(L,g_srv_ents_key_ref)){
          const uint8_t *grid=*(const uint8_t *const *)((const uint8_t *)em+FL_EM_GRID);
          if(grid && request.grid==(uintptr_t)grid)
              fl_repeat_observe(&fl_space.repeat,&request,
                  *(const SjMsvcSpatialCell *const *)(grid+8),
                  *(const SjMsvcSpatialCell *const *)(grid+16),ids,n);
      }
      /* No raw entity pointer or engine allocation survives into Lua.
       * A GC finalizer can re-enter the query during table allocation. */
      fl_end_native_query(&results,&oneof_ts,&cant_ts,&must_ts);
      if(n)fl_push_ordered(L,ids,n);
      else lua_createtable(L,0,0);
      if(ids!=local_ids) free(ids);
    }
    if (arg_base) {
      L->base[0].u64=L->top[-1].u64;
      L->top=L->base+1;
    }
    return 1;
  }
}

static int sj_srv_sim_find_entities_fast(void *sim_proxy, lua_State *L)
{
  FL_ROUTE(2,sim_proxy,L,0);
  if (!fl_vm_ok(L)) return fl_stock_find(sim_proxy,L);
  return sj_srv_sim_find_entities_impl(sim_proxy, L, 0);
}

/* Build 768513 has several QueryCircle template instantiations with the
 * same prologue. Only the FindEntities visitors use our tag/position context.
 * The client screen-picking version at 0x122040 calls a different visitor. */
static int sj_srv_query_visitor_matches(uintptr_t query, uintptr_t visitor)
{
  const uintptr_t call = query + 0x239;
  const uint8_t *p = (const uint8_t *)(g_srv_base + call);
  int32_t offset;
  memcpy(&offset, p + 1, sizeof(offset));
  if (p[0] == 0xe8 && call + 5 + offset == visitor) return 1;
  if (g_srv_log) g_srv_log("SrvOpt skip spatial query 0x%llx: unexpected visitor",
                           (unsigned long long)query);
  return 0;
}

static int sj_srv_install_opt7_8_spatial(int *out_sh, int *out_fe)
{
  static const uint8_t sig_sh[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x50, 0x10, 0x53,
    0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41
  };
  static const uint8_t sig_cc[8]    = {0x48, 0x83, 0xec, 0x38, 0xf3, 0x0f, 0x10, 0x22};
  static const uint8_t sig_vis[8]   = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74};
  static const uint8_t sig_fe[16]   = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18, 0x48
  };
  static const uint8_t sig_tctor[8] = {0x33, 0xc0, 0x48, 0x89, 0x49, 0x30, 0x89, 0x41};
  static const uint8_t sig_tdtor[5] = {0x48, 0x8b, 0x49, 0x38, 0xe9};
  static const uint8_t sig_thas[8]  = {0x8b, 0x41, 0x40, 0x85, 0xc0, 0x74, 0x5a, 0x4c};
  static const uint8_t sig_tadd_srv[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c};
  static const uint8_t sig_tadd_cli[8] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c};
  const uint8_t *sig_tadd = g_srv_rvas->is_client ? sig_tadd_cli : sig_tadd_srv;
  static const uint8_t sig_parse[8] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x56, 0x48, 0x83};
  static const uint8_t sig_emfe[8]  = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48};
  static const uint8_t sig_resv[8]  = {0x41, 0x54, 0x48, 0x83, 0xec, 0x40, 0x48, 0xc7};
  static const uint8_t sig_vinsn[8] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x56, 0x57, 0x41};
  static const uint8_t sig_free[6]  = {0x48, 0x8b, 0xd1, 0x33, 0xc9, 0xe9};
  int sh_ok = 0, fe_ok = 0;
  int tdtor_ok = 0;

  /* Opt 7: SpatialHash::QueryCircle (both cached & raw visitors) */
  if (sj_srv_query_visitor_matches(g_srv_rvas->spatial.query_cached, g_srv_rvas->spatial.vis_cached) &&
      sj_srv_query_visitor_matches(g_srv_rvas->spatial.query_raw, g_srv_rvas->spatial.vis_raw) &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.cell_circle, sig_cc, sizeof(sig_cc), "Spatial::CellCircle") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.vis_cached, sig_vis, sizeof(sig_vis), "Spatial::VisCached") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.vis_raw, sig_vis, sizeof(sig_vis), "Spatial::VisRaw")) {
    uintptr_t o1 = 0, o2 = 0;
    g_srv_cell_circle_fn     = (srv_cell_circle_fn)(g_srv_base + g_srv_rvas->spatial.cell_circle);
    g_srv_spatial_vis_cached = (srv_spatial_vis_fn)(g_srv_base + g_srv_rvas->spatial.vis_cached);
    g_srv_spatial_vis_raw    = (srv_spatial_vis_fn)(g_srv_base + g_srv_rvas->spatial.vis_raw);
    if (sj_srv_verify_bytes(g_srv_rvas->spatial.vec_insert_n, sig_vinsn, sizeof(sig_vinsn), "Spatial::VecInsertN"))
      g_srv_vec_insert_n = (srv_vec_insert_n_fn)(g_srv_base + g_srv_rvas->spatial.vec_insert_n);
    int q1 = sj_srv_install_detour(g_srv_rvas->spatial.query_cached, sig_sh, sizeof(sig_sh), 11,
                                   (uintptr_t)sj_srv_spatial_query_cached, &o1,
                                   "SpatialHash::QueryCached");
    int q2 = sj_srv_install_detour(g_srv_rvas->spatial.query_raw, sig_sh, sizeof(sig_sh), 11,
                                   (uintptr_t)sj_srv_spatial_query_raw, &o2,
                                   "SpatialHash::QueryRaw");
    sh_ok = (q1 && q2);
  }

  /* Opt 8: SimProxy::FindEntities fast path */
  if (sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_dtor, sig_tdtor, sizeof(sig_tdtor), "cTagSet::dtor")) {
    int32_t jmp_rel = 0;
    uintptr_t jmp_tgt;
    memcpy(&jmp_rel, (const uint8_t *)(g_srv_base + g_srv_rvas->spatial.tagset_dtor) + 5, 4);
    jmp_tgt = (uintptr_t)((intptr_t)(g_srv_rvas->spatial.tagset_dtor + 9) + (intptr_t)jmp_rel);
    if (jmp_tgt == g_srv_rvas->spatial.klei_free) {
      tdtor_ok = 1;
    } else if (g_srv_log) {
      g_srv_log("SrvOpt skip cTagSet::dtor: jmp target mismatch (got 0x%llx exp 0x%llx)",
                (unsigned long long)jmp_tgt, (unsigned long long)g_srv_rvas->spatial.klei_free);
    }
  }
  if (sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_ctor, sig_tctor, sizeof(sig_tctor), "cTagSet::ctor") &&
      tdtor_ok &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_has_tag, sig_thas, sizeof(sig_thas), "cTagSet::HasTag") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.tagset_add_tag, sig_tadd, 8, "cTagSet::AddTag") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.parse_tag_table, sig_parse, sizeof(sig_parse), "ParseTagTable") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.em_find_entities, sig_emfe, sizeof(sig_emfe), "EntMgr::FindEnts") &&
      sj_srv_verify_bytes(g_srv_rvas->spatial.vec_reserve, sig_resv, sizeof(sig_resv), "VecReserve") &&
#if FL_ROLE_CLIENT
      ((fl_context.process.compat&FL_COMPAT_WILD) ||
       sj_srv_verify_bytes(g_srv_rvas->spatial.klei_free, sig_free, sizeof(sig_free), "KleiFree"))) {
#else
      sj_srv_verify_bytes(g_srv_rvas->spatial.klei_free, sig_free, sizeof(sig_free), "KleiFree")) {
#endif /* FL_ROLE_CLIENT */
    uintptr_t o_fe = 0;
    g_srv_tagset_ctor = (srv_tagset_ctor_fn)(g_srv_base + g_srv_rvas->spatial.tagset_ctor);
    g_srv_tagset_dtor = (srv_tagset_dtor_fn)(g_srv_base + g_srv_rvas->spatial.tagset_dtor);
    g_srv_tagset_has  = (srv_tagset_has_fn)(g_srv_base + g_srv_rvas->spatial.tagset_has_tag);
    g_srv_tagset_add  = (srv_tagset_add_fn)(g_srv_base + g_srv_rvas->spatial.tagset_add_tag);
    g_srv_parse_tags  = (srv_parse_tags_fn)(g_srv_base + g_srv_rvas->spatial.parse_tag_table);
    g_srv_entmgr_find = (srv_entmgr_find_fn)(g_srv_base + g_srv_rvas->spatial.em_find_entities);
    g_srv_vec_reserve = (srv_vec_reserve_fn)(g_srv_base + g_srv_rvas->spatial.vec_reserve);
#if FL_ROLE_CLIENT
    /* The deferred branch above has no manual deallocator. */
    g_srv_klei_free = (fl_context.process.compat&FL_COMPAT_WILD) ? NULL :
        (srv_klei_free_fn)(g_srv_base + g_srv_rvas->spatial.klei_free);
#else
    g_srv_klei_free   = (srv_klei_free_fn)(g_srv_base + g_srv_rvas->spatial.klei_free);
#endif /* FL_ROLE_CLIENT */
    fe_ok = sj_srv_install_detour(g_srv_rvas->spatial.sim_find_entities, sig_fe, sizeof(sig_fe), 11,
                                  (uintptr_t)sj_srv_sim_find_entities_fast, &o_fe,
                                  "SimProxy::FindEntities");
    fl_stock_find=(int(*)(void*,lua_State*))o_fe;
  }

  *out_sh = sh_ok;
  *out_fe = fe_ok;
  return (sh_ok || fe_ok);
}

