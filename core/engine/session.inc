/* =========================================================================
** Client Coordination Helpers & Unified Dual-Profile Initialization
** ========================================================================= */

static void sj_dst_opt_win64_server_set_sim_gc_cb(sj_dst_opt_sim_gc_cb_fn cb)
{
  g_srv_sim_gc_client_cb = cb;
}

static void sj_dst_opt_win64_server_on_rm3_dtor(void)
{
  g_srv_opt2_host_dirty = 0;
  sj_srv_rm3_preser_on_reset();
}

static int sj_dst_opt_win64_server_rm3_deref_hooks_active(void)
{
  return g_srv_opt31_deref_hooked;
}

