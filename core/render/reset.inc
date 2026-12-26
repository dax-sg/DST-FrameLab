/* =========================================================================
** Public Entrypoints (Client-Only Hooks: Opt 3, Opt 7, Opt 8)
** ========================================================================= */

static void sj_dst_opt_win64_on_lua_close(lua_State *L)
{
  if (!g_opt_exe_base)
    return;
  if (L == NULL || g_pace_sim_L == L) {
#if FL_ROLE_CLIENT
    __atomic_add_fetch(&fl_render_epoch,1u,__ATOMIC_RELEASE);
#endif /* FL_ROLE_CLIENT */
    sj_pace_clear_sim_ref();
    sj_pace_reset_join_state();
    if (g_opt3_ready && g_pending.active) {
      int can_dealloc = 0;
      if (g_pending.rm != NULL && g_pending.peer != NULL &&
          *(void *const *)((const uint8_t *)g_pending.rm + 0x08) == g_pending.peer &&
          sj_rakpeer_is_active(g_pending.peer)) {
        can_dealloc = 1;
      }
      sj_pending_release(can_dealloc);
    }
  }
}
