/* One event per RM3 frame dispatch, independent of packet size,
   number of changed entities, and distance travelled. A paced join may
   finish the work on a later frame, so this is not a presentation event. */
static int sj_on_frame_packet_hook(void *rm, void *pkt, uint8_t *data,
                                   uint32_t length, const SjRakNetGUID *guid,
                                   uint8_t ignore_bytes, uint8_t world_id,
                                   uint64_t timestamp, uint8_t has_construction)
{
  int result;

  ++fl_packets;
  result = sj_on_frame_packet_impl(rm, pkt, data, length, guid,
                                   ignore_bytes, world_id, timestamp, has_construction);

  return result;
}

static void *sj_rakpeer_receive_hook(void *peer)
{
  if (!g_opt3_ready || g_client_net_budget_ms <= 0.0)
    return g_orig_rakpeer_receive(peer);

  /* Packet-boundary yield: previous packet in this frame's receive pass
     completed atomically and exhausted the frame budget. Return NULL once to
     exit cNetworkManager::Update's receive loop while leaving subsequent
     packets strictly in FIFO order for the next frame. A 10ms staleness cap
     plus UpdateGC resets guarantee zero starvation even when paused. */
  if (!g_pending.active && g_pace_frame_yield_pending &&
      peer == g_pace_frame_yield_peer) {
    int64_t since_yield = sj_qpc_now() - g_pace_frame_yield_qpc;
    int64_t stale_limit = sj_pace_stale_yield_ticks();
    sj_pace_reset_frame_budget();
    if (since_yield >= 0 && since_yield < stale_limit &&
        sj_is_pure_client() && sj_client_done_loading_map() &&
        sj_client_has_local_player() && g_pace_join_complete &&
        sj_rakpeer_is_active(peer)) {
#if FL_ROLE_CLIENT
      ++fl_receive_yields;
#endif /* FL_ROLE_CLIENT */
      return NULL;
    }
  }

  if (!g_pending.active) {
    void *pkt;
    int64_t now_qpc = sj_qpc_now();
    if (!g_pace_recv_loop_active || g_pace_recv_loop_peer != peer ||
        (g_pace_recv_loop_last_qpc != 0 &&
         (now_qpc - g_pace_recv_loop_last_qpc) >= sj_pace_stale_yield_ticks())) {
      g_pace_recv_loop_active = 1;
      g_pace_recv_loop_peer = peer;
      g_pace_recv_loop_ticks = 0;
      g_pace_recv_loop_last_qpc = 0;
    }
    pkt = g_orig_rakpeer_receive(peer);
    if (!pkt)
      sj_pace_reset_frame_budget();
    else if (g_pace_recv_loop_active && g_pace_recv_loop_peer == peer)
      g_pace_recv_loop_last_qpc = sj_qpc_now();
    return pkt;
  }

  if (g_pending.peer != peer)
    return g_orig_rakpeer_receive(peer);

  sj_pace_reset_frame_budget();

  if (!sj_rakpeer_is_active(peer)) {
    sj_pending_release(0);
    return NULL;
  }

#if !FL_ROLE_CLIENT
  /* Keep RakNet plugins / heartbeats / client outgoing updates alive. */
  sj_rakpeer_run_plugin_updates(peer);

  if (!g_pending.active)
    return NULL;

#endif /* FL_ROLE_CLIENT */
  /* Validate world, connection, mode, map & live Lua simulation state before resuming drain. */
  {
    SjRM3World *cur_world =
      *(SjRM3World **)((uint8_t *)g_pending.rm + 0x88 + (size_t)g_pending.world_id * 8);
    int sim_live = (g_pace_sim != NULL && g_pace_sim_L != NULL &&
                    *(lua_State *const *)((const uint8_t *)g_pace_sim + 0xb0) == g_pace_sim_L);
    if (cur_world != g_pending.world || !sj_world_has_conn(cur_world, g_pending.conn) ||
        !sj_is_pure_client() || !sj_client_done_loading_map() || !sim_live) {
      sj_pace_clear_sim_ref();
      sj_pace_reset_join_state();
      sj_pending_release(1);
#if FL_ROLE_CLIENT
      goto heartbeat;
#else
      return NULL;
#endif /* FL_ROLE_CLIENT */
    }
  }

  /* If ThePlayer went nil between frames while paused in PHYSICS_WAKE
     (e.g. Celestial Portal / c_despawn), flush any remaining deferred physics
     bodies synchronously so none are stranded, then reset join state so
     subsequent lobby/respawn packets run atomically. */
  if (!sj_client_has_local_player()) {
    (void)sj_pending_drain(1, 0);
    if (g_pending.active)
      sj_pending_release(1);
    sj_pace_reset_join_state();
#if FL_ROLE_CLIENT
    goto heartbeat;
  }

  /* A resumed packet must finish and be released before Receive can touch
     the FIFO. Carry its cost into the same receive loop, including teardown. */
  {
    int64_t start = sj_qpc_now();
    if (sj_pending_drain(0, 0) && g_pending.active) {
      int64_t done, spent;
      sj_pending_release(1);
      done = sj_qpc_now();
      spent = done - start;
      if (spent >= 0 && spent < sj_pace_budget_ticks() &&
          !g_pending.active && g_pace_join_complete && sj_rakpeer_is_active(peer) &&
          sj_is_pure_client() && sj_client_done_loading_map() && sj_client_has_local_player()) {
        void *pkt;
        g_pace_recv_loop_active = 1;
        g_pace_recv_loop_peer = peer;
        g_pace_recv_loop_ticks = spent;
        g_pace_recv_loop_last_qpc = done;
        pkt = g_orig_rakpeer_receive(peer); /* also pumps plugins once */
        if (!pkt) sj_pace_reset_frame_budget();
        else {
          ++fl_same_frame_packets;
          if (g_pace_recv_loop_active && g_pace_recv_loop_peer == peer)
            g_pace_recv_loop_last_qpc = sj_qpc_now();
        }
        return pkt;
      }
    }
  }
heartbeat:
  if (sj_rakpeer_is_active(peer)) sj_rakpeer_run_plugin_updates(peer);
#else
    return NULL;
  }

  if (sj_pending_drain(0, 0) && g_pending.active)
    sj_pending_release(1);

#endif /* FL_ROLE_CLIENT */
  return NULL;
}

static void sj_on_closed_conn_hook(void *rm, const void *sys_addr,
                                   const SjRakNetGUID *guid, int reason)
{
  if (!g_opt3_ready || !g_pending.active || g_pending.rm != rm ||
      !guid || guid->g == g_pending.conn_guid.g) {
    sj_pace_clear_sim_ref();
    sj_pace_reset_join_state();
    if (g_opt3_ready && g_pending.active && g_pending.rm == rm) {
      int can_dealloc = (g_pending.peer != NULL && sj_rakpeer_is_active(g_pending.peer));
      sj_pending_release(can_dealloc);
    }
  }
  g_orig_on_closed_conn(rm, sys_addr, guid, reason);
}

static void sj_rm3_dtor_hook(void *rm)
{
  sj_pace_clear_sim_ref();
  sj_pace_reset_join_state();
  if (g_opt3_ready && g_pending.active && g_pending.rm == rm) {
    /* Never call peer->DeallocatePacket during ~ReplicaManager3 teardown. */
    sj_pending_release(0);
  }
  g_orig_rm3_dtor(rm);
#ifdef FL_PACKET_TEST
  ++g_stub_srv_rm3_dtor_calls;
#endif
  sj_dst_opt_win64_server_on_rm3_dtor();
}

