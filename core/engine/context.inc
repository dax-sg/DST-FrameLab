/* Derived from f1sherb0y/StarveJIT, v1.1.4, commit 6f3672b, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#if !defined(FL_V8_LINK) && !LJ_HASGCARENA
#include "../spatial/cache.c"
#if !FL_ROLE_CLIENT
#include "../../server/src/groups.c"
#endif
#endif
FL_GLOBAL int      g_srv_fe_inval_hooks_ok FL_INIT(0);
typedef void (*srv_sim_update_gc_fn)(void *sim);
static srv_sim_update_gc_fn g_srv_orig_update_gc = NULL;
static void sj_srv_sim_update_gc_hook(void *sim)
{
  if (sim) {
    lua_State *L = *(lua_State *const *)((const uint8_t *)sim + 0xb0);
    if (g_srv_rvas->is_client && !sj_srv_is_pure_client())
      g_srv_opt2_host_dirty = 1;
    if (g_srv_sim_gc_client_cb)
      g_srv_sim_gc_client_cb(sim, L);
  }
  g_srv_orig_update_gc(sim);
}

static int sj_srv_install_client_clock(void)
{
  static const uint8_t sig_upd_gc[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83,
    0xec, 0x20, 0x45, 0x33, 0xc0, 0x48, 0x8b, 0xf9
  };
  uintptr_t orig = 0;

  if (!sj_srv_install_detour(g_srv_rvas->core.sim_update_gc, sig_upd_gc, sizeof(sig_upd_gc), 10,
                             (uintptr_t)sj_srv_sim_update_gc_hook, &orig,
                             "cSimulation::UpdateGC"))
    return 0;
  g_srv_orig_update_gc = (srv_sim_update_gc_fn)orig;
  return 1;
}

