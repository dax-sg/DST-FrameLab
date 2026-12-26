static int sj_world_has_conn(const SjRM3World *world, const void *conn)
{
  uint32_t i;
  if (!world || !conn)
    return 0;
  for (i = 0; i < world->conn_size; i++) {
    if (world->conn_items[i] == conn)
      return 1;
  }
  return 0;
}

static void *sj_resolve_replica_by_netid(void *net_id_mgr, uint64_t nid)
{
  void *obj = g_netid_get_obj(net_id_mgr, nid);
  if (obj) {
    void *(**vt)(void *) = *(void *(***)(void *))obj;
    void *parent = vt[0x30 / 8](obj);
    if (parent)
      obj = parent;
  }
  return obj;
}

/* Exact mirror of OnConstruction's 1-bit + (32-bit BE OR 10-bit LE) reader
   at 0x140392bcc..0x140392c8e and 0x140392f61..0x14039304b (x86-64 LE). */
static int sj_bs_read_range_u32(SjRakBitStream *bs, uint32_t *out)
{
  if (g_bs_unread_bits(bs) == 0)
    return 0;
  if (g_bs_read_bit(bs)) {
    return g_bs_read_u32(bs, out) != 0;
  } else {
    uint32_t tmp = 0;
    if (!g_bs_read_bits(bs, (uint8_t *)&tmp, 10, 1))
      return 0;
    *out = tmp;
    return 1;
  }
}

static void sj_pending_release(int dealloc_pkt)
{
  if (!g_pending.active)
    return;
  g_pending.active = 0;
  g_in_paced_construct = 0;
  g_in_paced_serialize = 0;
  g_bs_dtor(&g_pending.temp_bs);
  g_bs_dtor(&g_pending.bs);
  free(g_pending.replicas);
  free(g_pending.net_ids);
  free(g_pending.is_new);
  free(g_pending.deferred_phys);
  free(g_pending.deferred_map);
  g_pending.replicas          = NULL;
  g_pending.net_ids           = NULL;
  g_pending.is_new            = NULL;
  g_pending.deferred_phys     = NULL;
  g_pending.deferred_cnt      = 0;
  g_pending.deferred_cap      = 0;
  g_pending.deferred_map      = NULL;
  g_pending.deferred_map_cap  = 0;
  g_pending.deferred_map_mask = 0;
  if (dealloc_pkt && g_pending.peer && g_pending.pkt)
    sj_rakpeer_dealloc_packet(g_pending.peer, g_pending.pkt);
  g_pending.peer = NULL;
  g_pending.pkt  = NULL;
  g_pending.rm   = NULL;
  g_pending.world = NULL;
  g_pending.conn = NULL;
}

static inline int64_t sj_pace_budget_ticks(void)
{
  int64_t budget_ticks = (int64_t)(g_client_net_budget_ms * (double)g_qpc_freq / 1000.0);
  return (budget_ticks < 1) ? 1 : budget_ticks;
}

static inline int64_t sj_pace_stale_yield_ticks(void)
{
  int64_t ticks = g_qpc_freq / 100LL; /* 10ms stale-yield safety cap */
  return (ticks < 1) ? 1 : ticks;
}

/* Execute CONSTRUCT -> POST_CONSTRUCT -> DESTRUCT -> SERIALIZE atomically in
   one frame (never yielding to StaticScheduler between CONSTRUCT and SERIALIZE;
   splitting them lets tick-0 tasks like container_classified's
   RegisterNetListeners run before initial Deserialize / ReplicateEntity).
   Once SERIALIZE finishes, SJ_PHASE_PHYSICS_WAKE drains deferred Bullet rigid
   bodies in QPC-budgeted 16-body slices across frames (or synchronously to
   completion when ignore_budget != 0). Guarantees >= 1 batch of forward
   progress per call in PHYSICS_WAKE. Returns 1 when complete (or aborted by
   re-entrant teardown), 0 when yielded in PHYSICS_WAKE. */
static int sj_pending_drain(int ignore_budget, int64_t prior_ticks)
{
  int64_t start_ticks = sj_qpc_now();
  int64_t budget_ticks = sj_pace_budget_ticks();
  uint32_t work_done = 0;
  SjRM3World *world = g_pending.world;
  void *rm   = g_pending.rm;
  void *conn = g_pending.conn;

  if (prior_ticks < 0)
    prior_ticks = 0;

  while (g_pending.active && g_pending.phase != SJ_PHASE_DONE) {
    if (!ignore_budget && g_pending.phase == SJ_PHASE_PHYSICS_WAKE &&
        work_done > 0) {
      int64_t elapsed = sj_qpc_now() - start_ticks;
      if (elapsed < 0)
        elapsed = 0;
#if FL_ROLE_CLIENT
      if (prior_ticks + elapsed >= budget_ticks) {
        ++fl_deferred_yields;
        return 0;
      }
#else
      if (prior_ticks + elapsed >= budget_ticks)
        return 0;
#endif /* FL_ROLE_CLIENT */
    }

    if (g_pending.phase == SJ_PHASE_CONSTRUCT) {
      if (g_pending.idx >= g_pending.construct_count) {
        g_pending.phase = SJ_PHASE_POST_CONSTRUCT;
        g_pending.idx = 0;
        continue;
      }

      uint32_t i = g_pending.idx;
      uint64_t nid = 0;
      void *existing;
      uint8_t is_new;
      uint32_t payload_bits = 0;

      if (!g_bs_read_bits(&g_pending.bs, (uint8_t *)&nid, 24, 1)) {
        /* Truncated construction record: drop remainder of frame cleanly. */
        uint32_t rem = g_bs_unread_bits(&g_pending.bs);
        g_pending.construct_count = i;
        g_pending.destruct_count = 0;
        if (rem > 0)
          g_bs_ignore_bits(&g_pending.bs, rem);
        g_pending.phase = SJ_PHASE_POST_CONSTRUCT;
        g_pending.idx = 0;
        continue;
      }

      g_pending.last_net_id = nid;
      existing = sj_resolve_replica_by_netid(world->net_id_mgr, nid);
      is_new = g_bs_read_bit(&g_pending.bs);
      g_pending.is_new[i] = is_new;

      if (!sj_bs_read_range_u32(&g_pending.bs, &payload_bits) ||
          payload_bits > g_bs_unread_bits(&g_pending.bs)) {
        uint32_t rem = g_bs_unread_bits(&g_pending.bs);
        g_pending.construct_count = i;
        g_pending.destruct_count = 0;
        if (rem > 0)
          g_bs_ignore_bits(&g_pending.bs, rem);
        g_pending.phase = SJ_PHASE_POST_CONSTRUCT;
        g_pending.idx = 0;
        continue;
      }

      if (is_new) {
        if (existing) {
          *(void **)((uint8_t *)existing + 0x48) = rm;
          g_conn_set_constr(conn, existing, rm);
          g_bs_ignore_bits(&g_pending.bs, payload_bits);
          g_pending.replicas[i] = NULL;
          g_pending.net_ids[i] = 0;
        } else {
          void *(*alloc_rep)(void *, SjRakBitStream *, void *);
          void *rep;

          g_bs_read_bs(&g_pending.bs, &g_pending.temp_bs, payload_bits);
          g_bs_read_u64(&g_pending.temp_bs, &g_pending.creating_guid.g);

          alloc_rep = ((void *(**)(void *, SjRakBitStream *, void *))(*(void ***)conn))[0x08 / 8];
          g_in_paced_construct = 1;
          rep = alloc_rep(conn, &g_pending.temp_bs, rm);
          if (!g_pending.active) {
            g_in_paced_construct = 0;
            return 1;
          }
          if (!rep) {
            g_in_paced_construct = 0;
            g_bs_reset(&g_pending.temp_bs);
            g_pending.replicas[i] = NULL;
            g_pending.net_ids[i] = 0;
          } else {
            void **rvt = *(void ***)rep;
            uint8_t ok_q, ok_d;

            ((void (*)(void *, void *))rvt[0x08 / 8])(rep, world->net_id_mgr);
            ((void (*)(void *, uint64_t))rvt[0x20 / 8])(rep, nid);
            *(void **)((uint8_t *)rep + 0x48) = rm;
            *(uint64_t *)((uint8_t *)rep + 0x28) = g_pending.creating_guid.g;
            *(uint16_t *)((uint8_t *)rep + 0x30) = g_pending.creating_guid.system_index;

            ok_q = ((uint8_t (*)(void *, void *))rvt[0x50 / 8])(rep, conn);
            ok_d = (ok_q && g_pending.active)
              ? ((uint8_t (*)(void *, SjRakBitStream *, void *))rvt[0x68 / 8])(rep, &g_pending.temp_bs, conn)
              : 0;
            g_in_paced_construct = 0;
            if (!g_pending.active)
              return 1;
            if (ok_q && ok_d) {
              g_bs_reset(&g_pending.temp_bs);
              g_pending.replicas[i] = rep;
              g_pending.net_ids[i] = nid;
              g_rm3_ref_internal(rm, rep, world->world_id);
            } else {
              *(void **)((uint8_t *)rm + 0x78) = rep;
              ((void (*)(void *, void *))(*(void ***)rep)[0x90 / 8])(rep, conn);
              *(void **)((uint8_t *)rm + 0x78) = NULL;
              if (!g_pending.active)
                return 1;
              g_bs_reset(&g_pending.temp_bs);
              g_pending.replicas[i] = NULL;
              g_pending.net_ids[i] = 0;
            }
          }
        }
      } else {
        if (existing) {
          void **evt = *(void ***)existing;
          g_bs_read_bs(&g_pending.bs, &g_pending.temp_bs, payload_bits);
          ((void (*)(void *, SjRakBitStream *, void *))evt[0x78 / 8])(existing, &g_pending.temp_bs, conn);
          if (!g_pending.active)
            return 1;
          g_bs_reset(&g_pending.temp_bs);
          g_pending.replicas[i] = existing;
          g_pending.net_ids[i] = nid;
        } else {
          g_bs_ignore_bits(&g_pending.bs, payload_bits);
          g_pending.replicas[i] = NULL;
          g_pending.net_ids[i] = 0;
        }
      }

      if (!g_pending.active)
        return 1;
      g_pending.idx++;
      work_done++;
      continue;
    }

    if (g_pending.phase == SJ_PHASE_POST_CONSTRUCT) {
      /* Batch up to 16 lightweight post-construct records per QPC check. */
      uint32_t batch = 0;
      while (g_pending.active && g_pending.idx < g_pending.construct_count && batch < 16) {
        uint32_t i = g_pending.idx++;
        void *rep = g_pending.replicas[i];
        if (rep && g_pending.is_new[i]) {
          /* Verify rep is still live in NetworkIDManager across frame yield. */
          if (sj_resolve_replica_by_netid(world->net_id_mgr, g_pending.net_ids[i]) == rep) {
            uint32_t j;
            g_conn_add_constr(conn, rep, rm);
            for (j = 0; j < world->conn_size; j++) {
              void *other = world->conn_items[j];
              int qcm;
              if (!other || other == conn)
                continue;
              qcm = ((int (*)(void *))(*(void ***)other)[0x48 / 8])(other);
              if (qcm == 0 || qcm == 1) {
                uint32_t qsz = *(uint32_t *)((uint8_t *)other + 0x48);
                void **qitems = *(void ***)((uint8_t *)other + 0x40);
                uint32_t k;
                int found = 0;
                for (k = 0; k < qsz; k++) {
                  if (*(void **)qitems[k] == rep) {
                    found = 1;
                    break;
                  }
                }
                if (!found)
                  g_conn_add_query(other, rep, rm);
              }
            }
          }
          batch++;
        }
      }
      if (g_pending.idx >= g_pending.construct_count) {
        g_pending.phase = SJ_PHASE_DESTRUCT;
        g_pending.idx = 0;
      }
      work_done++;
      continue;
    }

    if (g_pending.phase == SJ_PHASE_DESTRUCT) {
      uint32_t min_bits;
      uint64_t nid = 0;
      void *rep;

      if (g_pending.idx >= g_pending.destruct_count) {
        g_pending.phase = SJ_PHASE_SERIALIZE;
        g_pending.idx = 0;
        continue;
      }

      min_bits = *g_destruct_min_bits_ptr;
      if (g_bs_unread_bits(&g_pending.bs) < min_bits) {
        uint32_t rem = g_bs_unread_bits(&g_pending.bs);
        if (rem > 0)
          g_bs_ignore_bits(&g_pending.bs, rem);
        g_pending.phase = SJ_PHASE_SERIALIZE;
        g_pending.idx = 0;
        continue;
      }

      if (g_bs_read_bits(&g_pending.bs, (uint8_t *)&nid, 24, 1))
        g_pending.last_net_id = nid;
      nid = g_pending.last_net_id;

      rep = sj_resolve_replica_by_netid(world->net_id_mgr, nid);
      if (!rep) {
        g_bs_ignore_bytes(&g_pending.bs, 8);
      } else {
        void **rvt;
        uint8_t relay;

        g_bs_read_u64(&g_pending.bs, (uint64_t *)((uint8_t *)rep + 0x38));
        rvt = *(void ***)rep;
        ((void (*)(void *, void *))rvt[0xc0 / 8])(rep, conn);
        rvt = *(void ***)rep;
        relay = ((uint8_t (*)(void *, void *))rvt[0x58 / 8])(rep, conn);
        if (relay) {
          SjRakNetGUID excl;
          void *item = rep;
          SjPtrList1 list1;
          memcpy(&excl, (const uint8_t *)conn + 0x20, sizeof(excl));
          list1.items = &item;
          list1.size = 1;
          list1.cap = 1;
          g_rm3_bcast_destr(rm, &list1, &excl, 0);
        }
        g_rm3_deref(rm, rep, 0);
        *(void **)((uint8_t *)rm + 0x78) = rep;
        ((void (*)(void *, void *))(*(void ***)rep)[0x90 / 8])(rep, conn);
        *(void **)((uint8_t *)rm + 0x78) = NULL;
      }

      if (!g_pending.active)
        return 1;
      g_pending.idx++;
      work_done++;
      continue;
    }

    if (g_pending.phase == SJ_PHASE_SERIALIZE) {
      uint32_t unread = g_bs_unread_bits(&g_pending.bs);
      uint32_t before_off;

      if (unread < 0x28U) {
        g_pending.phase = (g_pending.deferred_cnt > 0) ? SJ_PHASE_PHYSICS_WAKE : SJ_PHASE_DONE;
        g_pending.idx = 0;
        continue;
      }

      before_off = g_pending.bs.read_offset;
      g_in_paced_serialize = 1;
      g_rm3_on_serialize(rm, &g_pending.bs, conn, world, g_pending.timestamp);
      g_in_paced_serialize = 0;
      if (!g_pending.active)
        return 1;
      if (g_pending.bs.read_offset <= before_off) {
        /* Serialize record consumed no input; stop to mirror 0x140393c42. */
        g_pending.phase = (g_pending.deferred_cnt > 0) ? SJ_PHASE_PHYSICS_WAKE : SJ_PHASE_DONE;
        g_pending.idx = 0;
        continue;
      }
      work_done++;
      continue;
    }

    if (g_pending.phase == SJ_PHASE_PHYSICS_WAKE) {
      uint32_t batch = 0;
      while (g_pending.active && g_pending.deferred_cnt > 0 && batch < 16) {
        uint8_t *phys = (uint8_t *)sj_deferred_phys_pop();
        if (phys && sj_phys_should_be_in_world(phys)) {
          uint8_t *body = *(uint8_t *const *)(phys + FL_PH_BODY);
          uint8_t *pw   = *(uint8_t *const *)(phys + FL_PH_WORLD);
          if (body && pw && *(void *const *)(pw + 0x30) != NULL) {
            sj_phys_sync_transform_if_needed(phys, body);
            g_orig_phys_add_body(phys);
#if FL_ROLE_CLIENT
            ++fl_resumed_bodies;
#endif /* FL_ROLE_CLIENT */
            batch++;
          }
        }
      }
      if (g_pending.deferred_cnt == 0) {
        g_pending.phase = SJ_PHASE_DONE;
        break;
      }
      work_done++;
      continue;
    }
  }

  return 1;
}

static void      *g_pace_conn_seen = NULL;
static int        g_pace_join_complete = 0;
static int        g_pace_saw_join_burst = 0;
static int64_t    g_pace_map_done_qpc = 0;
static int64_t    g_pace_last_join_burst_qpc = 0;
static void      *g_pace_sim = NULL;
static lua_State *g_pace_sim_L = NULL;

/* Per-frame packet-boundary pacing state for cNetworkManager::Update's
   `while ((pkt = peer->Receive()) != NULL)` loop. Guarantees >= 1 complete
   atomic packet per frame while yielding between queued packets once the
   cumulative construction time in this receive pass reaches budget_ticks. */
static int        g_pace_recv_loop_active = 0;
static void      *g_pace_recv_loop_peer = NULL;
static int64_t    g_pace_recv_loop_ticks = 0;
static int64_t    g_pace_recv_loop_last_qpc = 0;
static int        g_pace_frame_yield_pending = 0;
static void      *g_pace_frame_yield_peer = NULL;
static int64_t    g_pace_frame_yield_qpc = 0;

static void sj_pace_reset_frame_budget(void)
{
  g_pace_recv_loop_active = 0;
  g_pace_recv_loop_peer = NULL;
  g_pace_recv_loop_ticks = 0;
  g_pace_recv_loop_last_qpc = 0;
  g_pace_frame_yield_pending = 0;
  g_pace_frame_yield_peer = NULL;
  g_pace_frame_yield_qpc = 0;
}

static void sj_pace_clear_sim_ref(void)
{
  g_pace_sim = NULL;
  g_pace_sim_L = NULL;
}

static void sj_pace_reset_join_state(void)
{
  g_pace_conn_seen = NULL;
  g_pace_join_complete = 0;
  g_pace_saw_join_burst = 0;
  g_pace_map_done_qpc = 0;
  g_pace_last_join_burst_qpc = 0;
  sj_pace_reset_frame_budget();
}

/* Stack-neutral, metamethod-free check of _G.ThePlayer.
   Returns 1 iff a live local player entity exists (i.e. not in lobby,
   despawned, or mid-character-switch via Celestial Portal / c_despawn). */
static int sj_client_has_local_player(void)
{
  lua_State *L;
  int has_player = 0;
  if (!g_pace_sim || !g_pace_sim_L)
    return 0;
  L = *(lua_State *const *)((const uint8_t *)g_pace_sim + 0xb0);
  if (!fl_vm_ok(L) || L != g_pace_sim_L || !lua_checkstack(L, 2))
    return 0;
  lua_pushliteral(L, "ThePlayer");
  lua_rawget(L, LUA_GLOBALSINDEX);
  has_player = !lua_isnil(L, -1);
  lua_pop(L, 1);
  return has_player;
}

static int sj_on_frame_packet_impl(void *rm, void *pkt, uint8_t *data,
                                   uint32_t length, const SjRakNetGUID *guid,
                                   uint8_t ignore_bytes, uint8_t world_id,
                                   uint64_t timestamp, uint8_t has_construction)
{
  SjRM3World *world;
  void *peer;
  void *conn;
  SjRakBitStream peek_bs;
  uint32_t construct_count = 0;
  uint32_t destruct_count = 0;
  uint64_t needed_bits;
  int64_t now_qpc;
  void **replicas = NULL;
  uint64_t *net_ids = NULL;
  uint8_t *is_new = NULL;

  if (!g_opt3_ready || g_pending.active || !sj_is_pure_client() ||
      g_client_net_budget_ms <= 0.0) {
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  /* While map loading / shard migration / world reset is in progress
     (cNetworkManager::m_doneLoadingMap == 0), reset join-completion tracking
     and always run OnFramePacket atomically. */
  if (!sj_client_done_loading_map()) {
    sj_pace_clear_sim_ref();
    if (g_pace_conn_seen != NULL || g_pace_join_complete ||
        g_pace_saw_join_burst || g_pace_map_done_qpc != 0) {
      sj_pace_reset_join_state();
    }
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  /* During mid-session despawn / character switch (LobbyScreen / Celestial Portal /
     c_despawn), m_doneLoadingMap stays 1 and conn is unchanged, but _G.ThePlayer
     becomes nil. Reset join-completion state and process respawn packets atomically
     so ThePlayer + player_classified + inventory_classified always construct together. */
  if (!sj_client_has_local_player()) {
    if (g_pace_join_complete || g_pace_saw_join_burst || g_pace_map_done_qpc != 0) {
      sj_pace_reset_join_state();
    }
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  if (!has_construction) {
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  peer  = *(void **)((uint8_t *)rm + 0x08);
  world = *(SjRM3World **)((uint8_t *)rm + 0x88 + (size_t)world_id * 8);
  if (!peer || !world || !guid) {
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }
  conn = sj_world_find_conn_by_guid(world, guid->g);
  if (!conn) {
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  if (conn != g_pace_conn_seen) {
    sj_pace_reset_join_state();
    g_pace_conn_seen = conn;
  }

  now_qpc = sj_qpc_now();
  if (g_pace_map_done_qpc == 0)
    g_pace_map_done_qpc = now_qpc;

  if (!g_pace_join_complete && g_qpc_freq > 0) {
    if (g_pace_saw_join_burst) {
      if ((now_qpc - g_pace_last_join_burst_qpc) >= g_qpc_freq * 2LL)
        g_pace_join_complete = 1;
    } else if ((now_qpc - g_pace_map_done_qpc) >= g_qpc_freq * 5LL) {
      g_pace_join_complete = 1;
    }
  }

  /* Peek construction + destruction counts without mutating RM3 state. */
  g_bs_init_buf(&peek_bs, data, length, 0);
  g_bs_ignore_bytes(&peek_bs, ignore_bytes);
  if (g_bs_read_bit(&peek_bs))
    sj_bs_read_range_u32(&peek_bs, &construct_count);
  if (g_bs_read_bit(&peek_bs))
    sj_bs_read_range_u32(&peek_bs, &destruct_count);

  /* Exempt small ticks and the entire initial world-join snapshot burst until
     2.0s after the final initial-join burst packet (or 5.0s after DoneLoadingMap
     if no >16 burst occurred). Splitting the initial join snapshot breaks
     player_classified._parent / inventorybar / PostProcessor bloom init.
     Post-join packets with 1..16 constructions run natively (zero alloc, 100%
     atomic) while still accounting toward the per-frame packet-boundary budget
     so multi-packet construction bursts pace smoothly across frames. */
  if (construct_count <= 16) {
    int orig_ret;
    int64_t orig_start = 0;
    int track_budget = (construct_count > 0 && g_pace_join_complete &&
                        g_pace_recv_loop_active && g_pace_recv_loop_peer == peer);
    g_bs_dtor(&peek_bs);
    if (track_budget)
      orig_start = sj_qpc_now();
    orig_ret = g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                      ignore_bytes, world_id, timestamp, has_construction);
    if (track_budget && orig_ret == 1 &&
        g_pace_recv_loop_active && g_pace_recv_loop_peer == peer) {
      int64_t done_qpc = sj_qpc_now();
      int64_t elapsed = done_qpc - orig_start;
      if (elapsed > 0)
        g_pace_recv_loop_ticks += elapsed;
      if (g_pace_recv_loop_ticks >= sj_pace_budget_ticks() &&
          g_pace_join_complete && g_pace_conn_seen == conn &&
          sj_is_pure_client() && sj_client_done_loading_map() &&
          sj_client_has_local_player()) {
        g_pace_frame_yield_pending = 1;
        g_pace_frame_yield_peer = peer;
        g_pace_frame_yield_qpc = done_qpc;
      }
    }
    return orig_ret;
  }
  if (!g_pace_join_complete) {
    g_pace_saw_join_burst = 1;
    g_pace_last_join_burst_qpc = now_qpc;
    g_bs_dtor(&peek_bs);
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  /* Verify header minimum bit budget (mirrors 0x140392d6e..0x140392d9d);
     if malformed, delegate to original so native error logging runs. */
  needed_bits = (uint64_t)destruct_count * (uint64_t)(*g_destruct_min_bits_ptr) +
                (uint64_t)construct_count * 36ULL;
  if (needed_bits > (uint64_t)g_bs_unread_bits(&peek_bs)) {
    g_bs_dtor(&peek_bs);
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  replicas = (void **)calloc(construct_count, sizeof(void *));
  net_ids  = (uint64_t *)calloc(construct_count, sizeof(uint64_t));
  is_new   = (uint8_t *)calloc(construct_count, sizeof(uint8_t));
  if (!replicas || !net_ids || !is_new) {
    free(replicas);
    free(net_ids);
    free(is_new);
    g_bs_dtor(&peek_bs);
    return g_orig_on_frame_packet(rm, pkt, data, length, guid,
                                  ignore_bytes, world_id, timestamp, has_construction);
  }

  /* Exact mirror of 0x140393b92 flow-control gate. */
  if (!g_rm3_check_flow(rm, 1)) {
    free(replicas);
    free(net_ids);
    free(is_new);
    g_bs_dtor(&peek_bs);
    sj_rakpeer_push_back_packet(peer, pkt, 1);
    return 3;
  }

  /* Take ownership of `pkt` for strictly-FIFO frame-budgeted draining. */
  memset(&g_pending, 0, sizeof(g_pending));
  g_pending.active          = 1;
  g_pending.phase           = SJ_PHASE_CONSTRUCT;
  g_pending.rm              = rm;
  g_pending.peer            = peer;
  g_pending.pkt             = pkt;
  g_pending.world           = world;
  g_pending.conn            = conn;
  g_pending.conn_guid       = *guid;
  g_pending.world_id        = world_id;
  g_pending.timestamp       = timestamp;
  g_pending.construct_count = construct_count;
  g_pending.destruct_count  = destruct_count;
  g_pending.replicas        = replicas;
  g_pending.net_ids         = net_ids;
  g_pending.is_new          = is_new;

  g_bs_init_buf(&g_pending.bs, data, length, 0);
  g_pending.bs.read_offset = peek_bs.read_offset;
  g_bs_dtor(&peek_bs);

  g_bs_init_default(&g_pending.temp_bs);
  g_raknet_guid_init(&g_pending.creating_guid);

  {
    int64_t drain_start = sj_qpc_now();
    int64_t prior_ticks = (g_pace_recv_loop_active && g_pace_recv_loop_peer == peer)
                          ? g_pace_recv_loop_ticks : 0;

    if (sj_pending_drain(0, prior_ticks)) {
      if (!g_pending.active)
        return 3; /* Re-entrant teardown already released/deallocated `pkt`. */
      /* Completed CONSTRUCT..SERIALIZE and all deferred physics wake: let
         caller deallocate `pkt` normally, and if the frame budget is spent,
         arm packet-boundary yield before the next Receive() in this frame. */
      sj_pending_release(0);
      if (g_pace_recv_loop_active && g_pace_recv_loop_peer == peer) {
        int64_t done_qpc = sj_qpc_now();
        int64_t elapsed = done_qpc - drain_start;
        if (elapsed > 0)
          g_pace_recv_loop_ticks += elapsed;
        if (g_pace_recv_loop_ticks >= sj_pace_budget_ticks() &&
            g_pace_join_complete && g_pace_conn_seen == conn &&
            sj_is_pure_client() && sj_client_done_loading_map() &&
            sj_client_has_local_player()) {
          g_pace_frame_yield_pending = 1;
          g_pace_frame_yield_peer = peer;
          g_pace_frame_yield_qpc = done_qpc;
        }
      }
      return 1;
    }
  }

  /* Return 3 (RR_STOP_PROCESSING): RakPeer::Receive keeps `pkt` alive and
     returns NULL immediately to yield the rest of this frame while
     SJ_PHASE_PHYSICS_WAKE drains deferred Bullet bodies on subsequent frames. */
  return 3;
}

