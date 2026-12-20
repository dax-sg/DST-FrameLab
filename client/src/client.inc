/* Derived from f1sherb0y/StarveJIT, v1.1.4, commit 6f3672b, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */

/* =========================================================================
** Pure-C Opt 7 / Opt 8 / Opt 9A Logic Helpers (host unit-testable)
** ========================================================================= */

static inline float sj_fabsf(float x)
{
  return (x < 0.0f) ? -x : x;
}

static inline int sj_isfinitef(float x)
{
  uint32_t bits;
  memcpy(&bits, &x, sizeof(bits));
  return (bits & 0x7f800000U) != 0x7f800000U;
}

/* --- Opt 7: Bloom NDC AABB Projection & Overlap State -------------------- */

#define SJ_BLOOM_MAX_RECTS 64

typedef struct SjBloomRect {
  float minx;
  float miny;
  float maxx;
  float maxy;
} SjBloomRect;

typedef struct SjBloomState {
  SjBloomRect rects[SJ_BLOOM_MAX_RECTS];
  int         count;
  int         fullscreen;
  int         pv_valid;
  int32_t     last_view_id;
  float       pv[16];
} SjBloomState;

static inline void sj_bloom_reset(SjBloomState *st)
{
  st->count = 0;
  st->fullscreen = 0;
  st->pv_valid = 0;
  st->last_view_id = -1;
}

/* Conservative rotation-invariant upper bound on world matrix scale (>= 1.0). */
static inline float sj_bloom_mat4_max_scale(const float m[16])
{
  float c0 = sj_fabsf(m[0]) + sj_fabsf(m[4]) + sj_fabsf(m[8]);
  float c1 = sj_fabsf(m[1]) + sj_fabsf(m[5]) + sj_fabsf(m[9]);
  float c2 = sj_fabsf(m[2]) + sj_fabsf(m[6]) + sj_fabsf(m[10]);
  float s = c0 > c1 ? c0 : c1;
  if (c2 > s) s = c2;
  if (!(s > 1.0f) || !sj_isfinitef(s)) s = 1.0f;
  return s;
}

/* Project an axis-aligned world box [x0..x1] x [y0..y1] x [z0..z1] through
   row-major PV (column-vector convention: clip = PV * [x, y, z, 1]^T).
   Returns 1 on success, 0 if any corner is behind camera (w <= 0.1) or non-finite. */
#include "bloom130.inc"
static inline int fl_project_scalar(const float pv[16],
                                        float x0, float y0, float z0,
                                        float x1, float y1, float z1,
                                        SjBloomRect *out_rect)
{
  const float xs[2] = { x0, x1 };
  const float ys[2] = { y0, y1 };
  const float zs[2] = { z0, z1 };
  float minx = 0.0f, miny = 0.0f, maxx = 0.0f, maxy = 0.0f;
  int first = 1;
  int ix, iy, iz;

  for (ix = 0; ix < 2; ix++) {
    float x = xs[ix];
    float px0 = pv[0] * x + pv[3];
    float py0 = pv[4] * x + pv[7];
    float pw0 = pv[12] * x + pv[15];
    for (iy = 0; iy < 2; iy++) {
      float y = ys[iy];
      float pxy0 = px0 + pv[1] * y;
      float pyy0 = py0 + pv[5] * y;
      float pwy0 = pw0 + pv[13] * y;
      for (iz = 0; iz < 2; iz++) {
        float z = zs[iz];
        float cw = pwy0 + pv[14] * z;
        float inv_w, nx, ny;
        if (!(cw > 0.1f) || !sj_isfinitef(cw))
          return 0;
        inv_w = 1.0f / cw;
        nx = (pxy0 + pv[2] * z) * inv_w;
        ny = (pyy0 + pv[6] * z) * inv_w;
        if (!sj_isfinitef(nx) || !sj_isfinitef(ny))
          return 0;
        if (first) {
          minx = maxx = nx;
          miny = maxy = ny;
          first = 0;
        } else {
          if (nx < minx) minx = nx;
          if (nx > maxx) maxx = nx;
          if (ny < miny) miny = ny;
          if (ny > maxy) maxy = ny;
        }
      }
    }
  }
  out_rect->minx = minx;
  out_rect->miny = miny;
  out_rect->maxx = maxx;
  out_rect->maxy = maxy;
  return 1;
}

static inline int sj_bloom_project_aabb(const float pv[16], float x0,float y0,float z0,
                                        float x1,float y1,float z1,SjBloomRect *rect)
{
  if (fl_render_fast) return fl_project8(pv,x0,y0,z0,x1,y1,z1,rect);
  return fl_project_scalar(pv,x0,y0,z0,x1,y1,z1,rect);
}

static inline void sj_bloom_add_world_aabb(SjBloomState *st, const float pv[16],
                                           float x0, float y0, float z0,
                                           float x1, float y1, float z1)
{
  SjBloomRect r;
  if (st->fullscreen)
    return;
  if (st->count >= SJ_BLOOM_MAX_RECTS) {
    st->fullscreen = 1;
    return;
  }
  if (!sj_bloom_project_aabb(pv, x0, y0, z0, x1, y1, z1, &r)) {
    st->fullscreen = 1;
    return;
  }
  st->rects[st->count++] = r;
}

static inline int sj_bloom_rects_overlap(const SjBloomRect *a, const SjBloomRect *b)
{
  return !(a->maxx < b->minx || a->minx > b->maxx ||
           a->maxy < b->miny || a->miny > b->maxy);
}

static inline int sj_bloom_overlaps_any(const SjBloomState *st, const SjBloomRect *r)
{
  int i;
  for (i = 0; i < st->count; i++) {
    if (sj_bloom_rects_overlap(r, &st->rects[i]))
      return 1;
  }
  return 0;
}

/* --- Opt 8: Uniform Value Cache, Hash-Slot Cache & fastanim_bones Trim --- */

#define SJ_UC_VAL_SETS   2048U
#define SJ_UC_VAL_MASK   (SJ_UC_VAL_SETS - 1U)
#define SJ_UC_SLOT_CAP   512U
#define SJ_UC_SLOT_MASK  (SJ_UC_SLOT_CAP - 1U)
#define SJ_FASTANIM_BONES_HASH 0x16b27f9dU

typedef struct SjUniformValEntry {
  const void *shader;
  const void *defs_base;
  uint32_t    gl_prog;
  int32_t     gl_loc;
  uint16_t    type;
  uint16_t    byte_size;
  uint8_t     valid;
  uint8_t     pad[3];
  uint8_t     bytes[64];
} SjUniformValEntry;

typedef struct SjUniformValSet {
  SjUniformValEntry way[2];
  uint8_t           next_evict;
} SjUniformValSet;

typedef struct SjUniformValCache {
  SjUniformValSet sets[SJ_UC_VAL_SETS];
} SjUniformValCache;

typedef struct SjUniformSlotEntry {
  uint32_t hash;
  uint32_t slot_idx;
  uint32_t gen;
} SjUniformSlotEntry;

typedef struct SjUniformSlotCache {
  const void        *last_utable;
  uint32_t           last_num_slots;
  uint32_t           gen;
  SjUniformSlotEntry entries[SJ_UC_SLOT_CAP];
} SjUniformSlotCache;

static inline uint32_t sj_uc_mix32(uint32_t x)
{
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

static inline void sj_uc_slot_validate_table(SjUniformSlotCache *sc,
                                             const void *utable,
                                             uint32_t num_slots)
{
  if (sc->last_utable != utable || num_slots < sc->last_num_slots || sc->gen == 0) {
    sc->gen++;
    if (sc->gen == 0) {
      memset(sc->entries, 0, sizeof(sc->entries));
      sc->gen = 1;
    }
    sc->last_utable = utable;
  }
  sc->last_num_slots = num_slots;
}

static inline int sj_uc_slot_lookup(const SjUniformSlotCache *sc,
                                    uint32_t hash, uint32_t num_slots,
                                    uint32_t *out_slot_idx)
{
  uint32_t base = sj_uc_mix32(hash) & SJ_UC_SLOT_MASK;
  uint32_t gen = sc->gen;
  uint32_t p;

  for (p = 0; p < 4; p++) {
    const SjUniformSlotEntry *e = &sc->entries[(base + p) & SJ_UC_SLOT_MASK];
    if (e->gen == gen && e->hash == hash) {
      if (e->slot_idx < num_slots) {
        *out_slot_idx = e->slot_idx;
        return 1;
      }
      return 0;
    }
  }
  return 0;
}

static inline void sj_uc_slot_insert(SjUniformSlotCache *sc,
                                     uint32_t hash, uint32_t slot_idx)
{
  uint32_t base = sj_uc_mix32(hash) & SJ_UC_SLOT_MASK;
  uint32_t gen = sc->gen;
  uint32_t p;
  SjUniformSlotEntry *target = &sc->entries[base];

  for (p = 0; p < 4; p++) {
    SjUniformSlotEntry *e = &sc->entries[(base + p) & SJ_UC_SLOT_MASK];
    if (e->gen != gen || e->hash == hash) {
      target = e;
      break;
    }
  }
  target->hash = hash;
  target->slot_idx = slot_idx;
  target->gen = gen;
}

/* Returns 1 if the cached uniform value matches (skip GL upload),
   or 0 if GL upload is required (updating the cache entry). */
static inline int fl_same_or_store_matrix(uint8_t *old,const void *data);
static inline int sj_uc_val_check_and_update(SjUniformValCache *vc,
                                             const void *shader,
                                             const void *defs_base,
                                             uint32_t gl_prog, int32_t gl_loc,
                                             uint16_t type,
                                             const void *data, size_t byte_size,
                                             int force_upload)
{
  uint32_t h;
  SjUniformValSet *set;
  SjUniformValEntry *e;
  int w;

  if (gl_prog == 0 || gl_loc < 0 || byte_size == 0 || byte_size > 64)
    return 0;

  h = (gl_prog * 2654435761U) ^ ((uint32_t)gl_loc * 2246822519U);
  h ^= h >> 16;
  set = &vc->sets[h & SJ_UC_VAL_MASK];

  for (w = 0; w < 2; w++) {
    e = &set->way[w];
    if (e->valid && e->gl_prog == gl_prog && e->gl_loc == gl_loc) {
      if (!force_upload &&
          e->shader == shader &&
          e->defs_base == defs_base &&
          e->type == type &&
          e->byte_size == (uint16_t)byte_size) {
        if (fl_render_fast && byte_size==64) return fl_same_or_store_matrix(e->bytes,data);
        if (memcmp(e->bytes,data,byte_size)==0) return 1;
      }
      e->shader = shader;
      e->defs_base = defs_base;
      e->type = type;
      e->byte_size = (uint16_t)byte_size;
      memcpy(e->bytes, data, byte_size);
      return 0;
    }
  }

  if (!set->way[0].valid) {
    w = 0;
  } else if (!set->way[1].valid) {
    w = 1;
  } else {
    w = (int)(set->next_evict & 1U);
    set->next_evict ^= 1U;
  }
  e = &set->way[w];
  e->shader = shader;
  e->defs_base = defs_base;
  e->gl_prog = gl_prog;
  e->gl_loc = gl_loc;
  e->type = type;
  e->byte_size = (uint16_t)byte_size;
  e->valid = 1;
  memcpy(e->bytes, data, byte_size);
  return 0;
}

static inline int sj_fastanim_bone_vec4_count_from_n(uint32_t n)
{
  if (n == 0)
    return 2;
  if (n >= 32U)
    return 64;
  return (int)(n * 2U);
}

static inline int32_t sj_fastanim_trim_count(int32_t orig_count, int active_vec4s)
{
  if (active_vec4s > 0 && active_vec4s < orig_count)
    return (int32_t)active_vec4s;
  return orig_count;
}

/* --- Opt 9A: Bullet stepSimulation maxSubSteps Cap ----------------------- */

static uintptr_t         g_opt_exe_base = 0;
static sj_dst_opt_log_fn g_opt_log = NULL;
static int64_t           g_qpc_freq = 0;

static inline int sj_is_pure_client(void)
{
#if FL_GAME_BUILD == 765779
  /* cNetworkManager *g_net_mgr = *(uint8_t**)(exe + 0x5faaf0); isServer = [0x309] */
  uint8_t *net_mgr = *(uint8_t *const *)(g_opt_exe_base + 0x5faaf0UL);
#else
  /* cNetworkManager *g_net_mgr = *(uint8_t**)(exe + 0x600b30); isServer = [0x309] */
  uint8_t *net_mgr = *(uint8_t *const *)(g_opt_exe_base + 0x600b30UL);
#endif
  return (net_mgr != NULL && net_mgr[0x309] == 0);
}

static inline int sj_client_done_loading_map(void)
{
  /* cNetworkManager::m_doneLoadingMap = [0x500] (set by TheNet:DoneLoadingMap
     at 0x1401c8605; cleared on ctor/reset/disconnect at 0x1401c7cc8 & 0x1401c9758). */
#if FL_GAME_BUILD == 765779
  uint8_t *net_mgr = *(uint8_t *const *)(g_opt_exe_base + 0x5faaf0UL);
#else
  uint8_t *net_mgr = *(uint8_t *const *)(g_opt_exe_base + 0x600b30UL);
#endif
  return (net_mgr != NULL && net_mgr[0x500] != 0);
}

#ifdef FL_PACKET_TEST
static int64_t g_sj_test_qpc_now;
static int g_sj_test_qpc_override;
static int g_stub_srv_rm3_dtor_calls;
#endif
static inline int64_t sj_qpc_now(void)
{
#ifdef FL_PACKET_TEST
  if (g_sj_test_qpc_override) return g_sj_test_qpc_now;
#endif
  LARGE_INTEGER li;
  QueryPerformanceCounter(&li);
  return (int64_t)li.QuadPart;
}


/* =========================================================================
** Opt 3: Client Strictly-FIFO Frame-Budgeted OnFramePacket Pacing
** ========================================================================= */

typedef struct SjRakNetGUID {
  uint64_t g;
  uint16_t system_index;
  uint8_t  pad[6];
} SjRakNetGUID; /* 16 bytes */

typedef struct SjRakBitStream {
  uint32_t number_of_bits_used;      /* +0x00 */
  uint32_t number_of_bits_allocated; /* +0x04 */
  uint32_t read_offset;              /* +0x08 */
  uint32_t pad0c;                    /* +0x0c */
  uint8_t *data;                     /* +0x10 */
  uint8_t  copy_data;                /* +0x18 */
  uint8_t  stack_data[256];          /* +0x19 .. +0x118 */
  uint8_t  pad[7];                   /* total 0x120 bytes */
} SjRakBitStream;

typedef struct SjRM3World {
  void   **conn_items;    /* +0x00 */
  uint32_t conn_size;     /* +0x08 */
  uint32_t conn_cap;      /* +0x0c */
  void   **replica_items; /* +0x10 */
  uint32_t replica_size;  /* +0x18 */
  uint32_t replica_cap;   /* +0x1c */
  uint8_t  world_id;      /* +0x20 */
  uint8_t  pad21[7];      /* +0x21 */
  void    *net_id_mgr;    /* +0x28 */
} SjRM3World;

typedef struct SjPtrList1 {
  void   **items;
  uint32_t size;
  uint32_t cap;
} SjPtrList1;

/* Hooked original function types */
typedef int   (*rm3_on_frame_packet_fn)(void *rm, void *pkt, uint8_t *data,
                                        uint32_t length, const SjRakNetGUID *guid,
                                        uint8_t ignore_bytes, uint8_t world_id,
                                        uint64_t timestamp, uint8_t has_construction);
typedef void *(*rakpeer_receive_fn)(void *peer);
typedef void  (*rm3_on_closed_conn_fn)(void *rm, const void *sys_addr,
                                       const SjRakNetGUID *guid, int reason);
typedef void  (*rm3_dtor_fn)(void *rm);

/* Direct DST binary helper function types (verified RVAs) */
typedef uint8_t (*rm3_check_flow_fn)(void *rm, uint8_t arg1);
typedef void    (*raknet_guid_init_fn)(SjRakNetGUID *out);
typedef void    (*bs_init_default_fn)(SjRakBitStream *bs);
typedef void    (*bs_init_buf_fn)(SjRakBitStream *bs, uint8_t *data,
                                  uint32_t len_bytes, uint8_t copy_data);
typedef void    (*bs_dtor_fn)(SjRakBitStream *bs);
typedef void    (*bs_reset_fn)(SjRakBitStream *bs);
typedef uint8_t (*bs_read_bit_fn)(SjRakBitStream *bs);
typedef uint8_t (*bs_read_bits_fn)(SjRakBitStream *bs, uint8_t *out,
                                   uint32_t num_bits, uint8_t align_right);
typedef void    (*bs_ignore_bits_fn)(SjRakBitStream *bs, uint32_t num_bits);
typedef void    (*bs_ignore_bytes_fn)(SjRakBitStream *bs, uint32_t num_bytes);
typedef uint8_t (*bs_read_bs_fn)(SjRakBitStream *src, SjRakBitStream *dst,
                                 uint32_t num_bits);
typedef uint32_t (*bs_unread_bits_fn)(const SjRakBitStream *bs);
typedef uint8_t (*bs_read_u32_fn)(SjRakBitStream *bs, uint32_t *out);
typedef uint8_t (*bs_read_u64_fn)(SjRakBitStream *bs, uint64_t *out);
typedef void   *(*netid_get_obj_fn)(void *net_id_mgr, uint64_t id);
typedef void    (*conn_set_constr_fn)(void *conn, void *replica, void *rm);
typedef int32_t (*rm3_ref_internal_fn)(void *rm, void *replica, uint8_t world_id);
typedef void    (*conn_add_constr_fn)(void *conn, void *replica, void *rm);
typedef void    (*conn_add_query_fn)(void *conn, void *replica, void *rm);
typedef void    (*rm3_bcast_destr_fn)(void *rm, SjPtrList1 *list,
                                      const SjRakNetGUID *excl_guid, uint8_t world_id);
typedef void    (*rm3_deref_fn)(void *rm, void *replica, uint8_t world_id);
typedef void    (*rm3_on_serialize_fn)(void *rm, SjRakBitStream *bs, void *conn,
                                       SjRM3World *world, uint64_t timestamp);

static rm3_on_frame_packet_fn g_orig_on_frame_packet = NULL;
static rakpeer_receive_fn     g_orig_rakpeer_receive = NULL;
static rm3_on_closed_conn_fn  g_orig_on_closed_conn = NULL;
static rm3_dtor_fn            g_orig_rm3_dtor = NULL;

static rm3_check_flow_fn      g_rm3_check_flow = NULL;
static raknet_guid_init_fn    g_raknet_guid_init = NULL;
static bs_init_default_fn     g_bs_init_default = NULL;
static bs_init_buf_fn         g_bs_init_buf = NULL;
static bs_dtor_fn             g_bs_dtor = NULL;
static bs_reset_fn            g_bs_reset = NULL;
static bs_read_bit_fn         g_bs_read_bit = NULL;
static bs_read_bits_fn        g_bs_read_bits = NULL;
static bs_ignore_bits_fn      g_bs_ignore_bits = NULL;
static bs_ignore_bytes_fn     g_bs_ignore_bytes = NULL;
static bs_read_bs_fn          g_bs_read_bs = NULL;
static bs_unread_bits_fn      g_bs_unread_bits = NULL;
static bs_read_u32_fn         g_bs_read_u32 = NULL;
static bs_read_u64_fn         g_bs_read_u64 = NULL;
static netid_get_obj_fn       g_netid_get_obj = NULL;
static conn_set_constr_fn     g_conn_set_constr = NULL;
static rm3_ref_internal_fn    g_rm3_ref_internal = NULL;
static conn_add_constr_fn     g_conn_add_constr = NULL;
static conn_add_query_fn      g_conn_add_query = NULL;
static rm3_bcast_destr_fn     g_rm3_bcast_destr = NULL;
static rm3_deref_fn           g_rm3_deref = NULL;
static rm3_on_serialize_fn    g_rm3_on_serialize = NULL;
static uint32_t              *g_destruct_min_bits_ptr = NULL;

typedef void (*phys_rigid_body_fn)(void *phys);
typedef void (*phys_dtor_fn)(void *phys);
typedef void (*bt_set_com_xform_fn)(void *body, const float *xform16);

static phys_rigid_body_fn  g_orig_phys_add_body = NULL;
static phys_rigid_body_fn  g_orig_phys_remove_body = NULL;
static phys_dtor_fn        g_orig_phys_dtor = NULL;
static bt_set_com_xform_fn g_bt_set_com_xform = NULL;

static int    g_opt3_ready = 0;
static int    g_opt3_phys_defer = 0;
static int    g_in_paced_construct = 0;
static int    g_in_paced_serialize = 0;
static double g_client_net_budget_ms = 5.0;

enum {
  SJ_PHASE_CONSTRUCT = 0,
  SJ_PHASE_POST_CONSTRUCT = 1,
  SJ_PHASE_DESTRUCT = 2,
  SJ_PHASE_SERIALIZE = 3,
  SJ_PHASE_PHYSICS_WAKE = 4,
  SJ_PHASE_DONE = 5
};

typedef struct SjPhysMapSlot {
  void    *ptr;
  uint32_t idx;
  uint32_t pad;
} SjPhysMapSlot;

typedef struct SjPendingFrame {
  int            active;
  int            phase;
  void          *rm;
  void          *peer;
  void          *pkt;
  SjRM3World    *world;
  void          *conn;
  SjRakNetGUID   conn_guid;
  SjRakNetGUID   creating_guid;
  uint8_t        world_id;
  uint64_t       timestamp;
  SjRakBitStream bs;
  SjRakBitStream temp_bs;
  uint32_t       construct_count;
  uint32_t       destruct_count;
  uint32_t       idx;
  uint64_t       last_net_id;
  void         **replicas;
  uint64_t      *net_ids;
  uint8_t       *is_new;
  void         **deferred_phys;
  uint32_t       deferred_cnt;
  uint32_t       deferred_cap;
  SjPhysMapSlot *deferred_map;
  uint32_t       deferred_map_cap;
  uint32_t       deferred_map_mask;
} SjPendingFrame;

static SjPendingFrame g_pending;

static inline uint32_t sj_ptr_hash(const void *p)
{
  uint64_t x = (uint64_t)(uintptr_t)p;
  x >>= 4;
  x ^= x >> 33;
  x *= 0xff51afd7ed558ccdULL;
  x ^= x >> 33;
  x *= 0xc4ceb9fe1a85ec53ULL;
  x ^= x >> 33;
  return (uint32_t)x;
}

static int sj_deferred_phys_grow_map(uint32_t min_cap)
{
  uint32_t new_cap = g_pending.deferred_map_cap ? (g_pending.deferred_map_cap * 2U) : 256U;
  uint32_t new_mask, i;
  SjPhysMapSlot *new_map;

  while (new_cap < min_cap) {
    if (new_cap > 0x40000000U)
      return 0;
    new_cap *= 2U;
  }
  new_map = (SjPhysMapSlot *)calloc(new_cap, sizeof(SjPhysMapSlot));
  if (!new_map)
    return 0;
  new_mask = new_cap - 1U;
  if (g_pending.deferred_map) {
    for (i = 0; i < g_pending.deferred_map_cap; i++) {
      if (g_pending.deferred_map[i].ptr != NULL) {
        uint32_t pos = sj_ptr_hash(g_pending.deferred_map[i].ptr) & new_mask;
        while (new_map[pos].ptr != NULL)
          pos = (pos + 1U) & new_mask;
        new_map[pos] = g_pending.deferred_map[i];
      }
    }
    free(g_pending.deferred_map);
  }
  g_pending.deferred_map = new_map;
  g_pending.deferred_map_cap = new_cap;
  g_pending.deferred_map_mask = new_mask;
  return 1;
}

static int sj_deferred_phys_contains(const void *phys)
{
  uint32_t mask, pos;

  if (!phys || !g_pending.deferred_map || g_pending.deferred_cnt == 0)
    return 0;
  mask = g_pending.deferred_map_mask;
  pos = sj_ptr_hash(phys) & mask;
  while (g_pending.deferred_map[pos].ptr != NULL) {
    if (g_pending.deferred_map[pos].ptr == phys)
      return 1;
    pos = (pos + 1U) & mask;
  }
  return 0;
}

static int sj_deferred_phys_add(void *phys)
{
  uint32_t mask, pos, idx;

  if (!phys)
    return 0;
  if (g_pending.deferred_map && g_pending.deferred_cnt > 0) {
    mask = g_pending.deferred_map_mask;
    pos = sj_ptr_hash(phys) & mask;
    while (g_pending.deferred_map[pos].ptr != NULL) {
      if (g_pending.deferred_map[pos].ptr == phys)
        return 1; /* already deferred (deduplicated) */
      pos = (pos + 1U) & mask;
    }
  }
  if (g_pending.deferred_cnt >= g_pending.deferred_cap) {
    uint32_t new_cap = g_pending.deferred_cap ? (g_pending.deferred_cap * 2U) : 128U;
    void **new_arr;
    if (new_cap < g_pending.deferred_cap)
      return 0;
    new_arr = (void **)realloc(g_pending.deferred_phys, (size_t)new_cap * sizeof(void *));
    if (!new_arr)
      return 0;
    g_pending.deferred_phys = new_arr;
    g_pending.deferred_cap = new_cap;
  }
  if (!g_pending.deferred_map ||
      (uint64_t)(g_pending.deferred_cnt + 1U) * 4ULL >=
      (uint64_t)g_pending.deferred_map_cap * 3ULL) {
    if (!sj_deferred_phys_grow_map(g_pending.deferred_map_cap
                                   ? (g_pending.deferred_map_cap * 2U) : 256U))
      return 0;
  }
  mask = g_pending.deferred_map_mask;
  pos = sj_ptr_hash(phys) & mask;
  while (g_pending.deferred_map[pos].ptr != NULL)
    pos = (pos + 1U) & mask;
  idx = g_pending.deferred_cnt++;
  g_pending.deferred_phys[idx] = phys;
  g_pending.deferred_map[pos].ptr = phys;
  g_pending.deferred_map[pos].idx = idx;
  return 1;
}

/* Linear-probing backward-shift erase (Knuth Algorithm R, zero tombstones). */
static void sj_deferred_phys_map_erase_pos(uint32_t pos)
{
  uint32_t mask = g_pending.deferred_map_mask;
  uint32_t hole = pos;
  uint32_t cur = (hole + 1U) & mask;

  while (g_pending.deferred_map[cur].ptr != NULL) {
    uint32_t home = sj_ptr_hash(g_pending.deferred_map[cur].ptr) & mask;
    if (((cur - home) & mask) >= ((cur - hole) & mask)) {
      g_pending.deferred_map[hole] = g_pending.deferred_map[cur];
      hole = cur;
    }
    cur = (cur + 1U) & mask;
  }
  g_pending.deferred_map[hole].ptr = NULL;
  g_pending.deferred_map[hole].idx = 0;
}

static int sj_deferred_phys_remove(const void *phys)
{
  uint32_t mask, pos, idx, last_idx;

  if (!phys || !g_pending.deferred_map || g_pending.deferred_cnt == 0)
    return 0;
  mask = g_pending.deferred_map_mask;
  pos = sj_ptr_hash(phys) & mask;
  while (g_pending.deferred_map[pos].ptr != NULL) {
    if (g_pending.deferred_map[pos].ptr == phys) {
      idx = g_pending.deferred_map[pos].idx;
      last_idx = --g_pending.deferred_cnt;
      sj_deferred_phys_map_erase_pos(pos);
      if (idx != last_idx) {
        void *moved = g_pending.deferred_phys[last_idx];
        uint32_t mpos = sj_ptr_hash(moved) & mask;
        g_pending.deferred_phys[idx] = moved;
        while (g_pending.deferred_map[mpos].ptr != NULL) {
          if (g_pending.deferred_map[mpos].ptr == moved) {
            g_pending.deferred_map[mpos].idx = idx;
            break;
          }
          mpos = (mpos + 1U) & mask;
        }
      }
      return 1;
    }
    pos = (pos + 1U) & mask;
  }
  return 0;
}

static void *sj_deferred_phys_pop(void)
{
  void *phys;
  uint32_t mask, pos;

  if (g_pending.deferred_cnt == 0)
    return NULL;
  phys = g_pending.deferred_phys[--g_pending.deferred_cnt];
  if (g_pending.deferred_map) {
    mask = g_pending.deferred_map_mask;
    pos = sj_ptr_hash(phys) & mask;
    while (g_pending.deferred_map[pos].ptr != NULL) {
      if (g_pending.deferred_map[pos].ptr == phys) {
        sj_deferred_phys_map_erase_pos(pos);
        break;
      }
      pos = (pos + 1U) & mask;
    }
  }
  return phys;
}

/* Exact mirror of PhysicsComponent::UpdateWorldMembership (0x1400a5850..0x1400a58a4). */
static int sj_phys_should_be_in_world(const uint8_t *phys)
{
  const uint8_t *body = *(const uint8_t *const *)(phys + FL_PH_BODY);
  const uint8_t *ent;

  if (!body)
    return 0;
  if (*(void *const *)(body + 0xc8) != NULL)
    return 0; /* already has m_broadphaseHandle */
  if (phys[FL_PH_ACTIVE] == 0)
    return 0; /* m_active == false */
  ent = *(const uint8_t *const *)(phys + 0x18);
  if (!ent)
    return 0;
  if (*(const uint16_t *)(phys + FL_PH_WAKE_COUNT) == 0 &&
      ent[0x1c4] != 0 &&
      phys[FL_PH_KEEP_ON_SLEEP] == 0)
    return 0; /* entity sleeping and not force-active / dontRemoveOnSleep */
  if (*(void *const *)(ent + 0xa0) != NULL)
    return 0; /* entity attached to parent (e.g. inventory/container) */
  return 1;
}

/* Ensure btRigidBody::m_worldTransform matches TransformComponent local pos
   (ITransform::vt[0x30] = trans+0x38) before adding to Bullet. In practice
   TransformComponent::Deserialize already calls PhysicsComponent::Teleport
   (0x1400a61b0), which updates m_motionState + m_worldTransform even when
   m_broadphaseHandle == NULL; this guards any direct Transform::SetPosition. */
static void sj_phys_sync_transform_if_needed(uint8_t *phys, uint8_t *body)
{
  const uint8_t *trans = *(const uint8_t *const *)(phys + FL_PH_TRANSFORM);
  const float *tpos;
  const float *bpos;

  if (!trans || !g_bt_set_com_xform)
    return;
  tpos = (const float *)(trans + 0x38);
  bpos = (const float *)(body + 0x40);
  if (bpos[0] != tpos[0] || bpos[1] != tpos[1] || bpos[2] != tpos[2]) {
    uint8_t *motion = *(uint8_t *const *)(phys + FL_PH_MOTION);
#ifdef _MSC_VER
    __declspec(align(16)) float xform[16];
#else
    __attribute__((aligned(16))) float xform[16];
#endif
    if (motion) {
      float *morg = (float *)(motion + 0x40);
      morg[0] = tpos[0];
      morg[1] = tpos[1];
      morg[2] = tpos[2];
      morg[3] = 0.0f;
    }
    memcpy(xform, body + 0x10, 12 * sizeof(float));
    xform[12] = tpos[0];
    xform[13] = tpos[1];
    xform[14] = tpos[2];
    xform[15] = 0.0f;
    g_bt_set_com_xform(body, xform);
  }
}

static void sj_phys_add_rigid_body_hook(void *phys)
{
  if (g_opt3_phys_defer && g_pending.active && phys != NULL) {
    if (g_in_paced_construct) {
      const uint8_t *body = *(const uint8_t *const *)((const uint8_t *)phys + FL_PH_BODY);
      if (body != NULL && *(void *const *)(body + 0xc8) == NULL) {
        if (sj_deferred_phys_add(phys))
          return;
      }
    } else if (g_in_paced_serialize) {
      /* NetworkComponent::Deserialize (0x1400a9270) runs Transform::Deserialize
         before PhysicsComponent::Deserialize, so entity is already at real (x,y,z). */
      if (g_pending.deferred_cnt > 0 && sj_deferred_phys_remove(phys)) {
        uint8_t *body = *(uint8_t *const *)((uint8_t *)phys + FL_PH_BODY);
        if (body != NULL)
          sj_phys_sync_transform_if_needed((uint8_t *)phys, body);
      }
    } else if (g_pending.deferred_cnt > 0) {
      if (g_pending.phase == SJ_PHASE_PHYSICS_WAKE) {
        /* Between frames during PHYSICS_WAKE, CONSTRUCT..SERIALIZE have already
           completed at real world positions. If Lua/engine explicitly adds a
           still-deferred body now, erase it from deferred_phys, sync its
           transform if needed, and let Bullet add it immediately. */
        if (sj_deferred_phys_remove(phys)) {
          uint8_t *body = *(uint8_t *const *)((uint8_t *)phys + FL_PH_BODY);
          if (body != NULL)
            sj_phys_sync_transform_if_needed((uint8_t *)phys, body);
        }
      } else if (sj_deferred_phys_contains(phys)) {
        /* Still inside CONSTRUCT..DESTRUCT before SERIALIZE positions entities. */
        return;
      }
    }
  }
  g_orig_phys_add_body(phys);
}

static void sj_phys_remove_rigid_body_hook(void *phys)
{
  if (g_pending.deferred_cnt > 0 && phys != NULL)
    sj_deferred_phys_remove(phys);
  g_orig_phys_remove_body(phys);
}

static void sj_phys_dtor_hook(void *phys)
{
  if (g_pending.deferred_cnt > 0 && phys != NULL)
    sj_deferred_phys_remove(phys);
  g_orig_phys_dtor(phys);
}

static inline uint8_t sj_rakpeer_is_active(void *peer)
{
  uint8_t (**vt)(void *) = *(uint8_t (***)(void *))peer;
  return vt[0x78 / 8](peer);
}

static inline void sj_rakpeer_dealloc_packet(void *peer, void *pkt)
{
  void (**vt)(void *, void *) = *(void (***)(void *, void *))peer;
  vt[0xc0 / 8](peer, pkt);
}

static inline void sj_rakpeer_push_back_packet(void *peer, void *pkt, uint8_t push_at_head)
{
  void (**vt)(void *, void *, uint8_t) = *(void (***)(void *, void *, uint8_t))peer;
  vt[0x240 / 8](peer, pkt, push_at_head);
}

static void sj_rakpeer_run_plugin_updates(void *peer)
{
  uint8_t *p = (uint8_t *)peer;
  uint32_t i;

  for (i = 0; i < *(uint32_t *)(p + 0x350); i++) {
    void **list = *(void ***)(p + 0x348);
    void *plug = list[i];
    if (plug) {
      void (**vt)(void *) = *(void (***)(void *))plug;
      vt[0x18 / 8](plug);
    }
  }
  for (i = 0; i < *(uint32_t *)(p + 0x360); i++) {
    void **list = *(void ***)(p + 0x358);
    void *plug = list[i];
    if (plug) {
      void (**vt)(void *) = *(void (***)(void *))plug;
      vt[0x18 / 8](plug);
    }
  }
}

static void *sj_world_find_conn_by_guid(const SjRM3World *world, uint64_t guid_g)
{
  uint32_t i;
  if (!world)
    return NULL;
  for (i = 0; i < world->conn_size; i++) {
    void *c = world->conn_items[i];
    if (c && *(const uint64_t *)((const uint8_t *)c + 0x20) == guid_g)
      return c;
  }
  return NULL;
}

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
      if (prior_ticks + elapsed >= budget_ticks) {
        ++fl_deferred_yields;
        return 0;
      }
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
            ++fl_resumed_bodies;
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
      ++fl_receive_yields;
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
      goto heartbeat;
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

static int sj_install_opt3_net_pacing(int *out_phys_defer)
{
  static const uint8_t sig_on_frame[16] = {
    0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
    0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec
  };
  static const uint8_t sig_rm3_dtor[16] = {
    0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89,
#if FL_GAME_BUILD == 765779
    0x74, 0x24, 0x40, 0x48, 0x8d, 0x05, 0x6e, 0xdb
#else
    0x74, 0x24, 0x40, 0x48, 0x8d, 0x05, 0x0e, 0xf7
#endif
  };
  static const uint8_t sig_phys_add[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
#if FL_GAME_BUILD == 765779
    0x51, 0x78, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xd2
#else
    0x91, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_phys_remove[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
#if FL_GAME_BUILD == 765779
    0x41, 0x78, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xc0
#else
    0x81, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_phys_dtor[16] = {
#if FL_GAME_BUILD == 765779
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
    0x91, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8d, 0x05
#elif FL_GAME_BUILD == 768513
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8d,
    0x05, 0xb3, 0x57, 0x42, 0x00, 0x48, 0x8b, 0xd9
#else
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8d,
    0x05, 0xc3, 0x57, 0x42, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_bt_set_com[8] = {
    0x8b, 0x81, 0xe8, 0x00, 0x00, 0x00, 0xd1, 0xe8
  };

  /* Direct helper 8-byte (4-byte for bs_ignore_bits) signature table */
  static const struct {
    uintptr_t rva;
    uint8_t   sig[8];
    size_t    len;
    const char *name;
  } helpers[] = {
#if FL_GAME_BUILD == 765779
    { 0x38d990UL, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x83}, 8, "rm3_check_flow" },
    { 0x38acb0UL, {0xb8, 0xff, 0xff, 0x00, 0x00, 0x66, 0x89, 0x41}, 8, "raknet_guid_init" },
    { 0x38c3b0UL, {0x33, 0xc0, 0xc7, 0x41, 0x04, 0x00, 0x08, 0x00}, 8, "bs_init_default" },
    { 0x38c450UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "bs_init_buf" },
    { 0x38c510UL, {0x48, 0x83, 0xec, 0x28, 0x80, 0x79, 0x18, 0x00}, 8, "bs_dtor" },
    { 0x38c540UL, {0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x08, 0xc3}, 8, "bs_reset" },
    { 0x38c570UL, {0x44, 0x8b, 0x49, 0x08, 0x8b, 0x01, 0x4c, 0x8b}, 8, "bs_read_bit" },
    { 0x38c630UL, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74}, 8, "bs_read_bits" },
    { 0x38ccc0UL, {0x01, 0x51, 0x08, 0xc3, 0x00, 0x00, 0x00, 0x00}, 4, "bs_ignore_bits" },
    { 0x38ccd0UL, {0x8d, 0x04, 0xd5, 0x00, 0x00, 0x00, 0x00, 0x01}, 8, "bs_ignore_bytes" },
    { 0x38cfa0UL, {0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x49, 0x08}, 8, "bs_read_bs" },
    { 0x03e100UL, {0x8b, 0x51, 0x08, 0x8b, 0x01, 0x3b, 0xd0, 0x76}, 8, "bs_unread_bits" },
    { 0x03e5f0UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "bs_read_u32" },
    { 0x09e670UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57, 0x48, 0x83}, 8, "bs_read_u64" },
    { 0x3a6a80UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "netid_get_obj" },
    { 0x3903f0UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "conn_set_constr" },
    { 0x38e760UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x54}, 8, "rm3_ref_internal" },
    { 0x38fa70UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x74}, 8, "conn_add_constr" },
    { 0x38f980UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c}, 8, "conn_add_query" },
    { 0x38ed40UL, {0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x54, 0x41, 0x55}, 8, "rm3_bcast_destr" },
    { 0x392330UL, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c}, 8, "rm3_deref" },
    { 0x38e9d0UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, "rm3_on_serialize" }
#elif FL_GAME_BUILD == 768513
    { 0x391750UL, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x83}, 8, "rm3_check_flow" },
    { 0x38ea70UL, {0xb8, 0xff, 0xff, 0x00, 0x00, 0x66, 0x89, 0x41}, 8, "raknet_guid_init" },
    { 0x390170UL, {0x33, 0xc0, 0xc7, 0x41, 0x04, 0x00, 0x08, 0x00}, 8, "bs_init_default" },
    { 0x390210UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "bs_init_buf" },
    { 0x3902d0UL, {0x48, 0x83, 0xec, 0x28, 0x80, 0x79, 0x18, 0x00}, 8, "bs_dtor" },
    { 0x390300UL, {0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x08, 0xc3}, 8, "bs_reset" },
    { 0x390330UL, {0x44, 0x8b, 0x49, 0x08, 0x8b, 0x01, 0x4c, 0x8b}, 8, "bs_read_bit" },
    { 0x3903f0UL, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74}, 8, "bs_read_bits" },
    { 0x390990UL, {0x01, 0x51, 0x08, 0xc3, 0x00, 0x00, 0x00, 0x00}, 4, "bs_ignore_bits" },
    { 0x3909a0UL, {0x8d, 0x04, 0xd5, 0x00, 0x00, 0x00, 0x00, 0x01}, 8, "bs_ignore_bytes" },
    { 0x390c70UL, {0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x49, 0x08}, 8, "bs_read_bs" },
    { 0x03f070UL, {0x8b, 0x51, 0x08, 0x8b, 0x01, 0x3b, 0xd0, 0x76}, 8, "bs_unread_bits" },
    { 0x042380UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "bs_read_u32" },
    { 0x042420UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57, 0x48, 0x83}, 8, "bs_read_u64" },
    { 0x3aa920UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "netid_get_obj" },
    { 0x3941b0UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "conn_set_constr" },
    { 0x392520UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x54}, 8, "rm3_ref_internal" },
    { 0x393830UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x74}, 8, "conn_add_constr" },
    { 0x393740UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c}, 8, "conn_add_query" },
    { 0x392b00UL, {0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x54, 0x41, 0x55}, 8, "rm3_bcast_destr" },
    { 0x3960f0UL, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c}, 8, "rm3_deref" },
    { 0x392790UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, "rm3_on_serialize" }
#else
    { 0x391750UL, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x83}, 8, "rm3_check_flow" },
    { 0x38ea60UL, {0xb8, 0xff, 0xff, 0x00, 0x00, 0x66, 0x89, 0x41}, 8, "raknet_guid_init" },
    { 0x390160UL, {0x33, 0xc0, 0xc7, 0x41, 0x04, 0x00, 0x08, 0x00}, 8, "bs_init_default" },
    { 0x390200UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "bs_init_buf" },
    { 0x3902c0UL, {0x48, 0x83, 0xec, 0x28, 0x80, 0x79, 0x18, 0x00}, 8, "bs_dtor" },
    { 0x3902f0UL, {0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x08, 0xc3}, 8, "bs_reset" },
    { 0x390320UL, {0x44, 0x8b, 0x49, 0x08, 0x8b, 0x01, 0x4c, 0x8b}, 8, "bs_read_bit" },
    { 0x3903e0UL, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74}, 8, "bs_read_bits" },
    { 0x390980UL, {0x01, 0x51, 0x08, 0xc3, 0x00, 0x00, 0x00, 0x00}, 4, "bs_ignore_bits" },
    { 0x390990UL, {0x8d, 0x04, 0xd5, 0x00, 0x00, 0x00, 0x00, 0x01}, 8, "bs_ignore_bytes" },
    { 0x390c70UL, {0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x49, 0x08}, 8, "bs_read_bs" },
    { 0x3f050UL, {0x8b, 0x51, 0x08, 0x8b, 0x01, 0x3b, 0xd0, 0x76}, 8, "bs_unread_bits" },
    { 0x42350UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "bs_read_u32" },
    { 0x423f0UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57, 0x48, 0x83}, 8, "bs_read_u64" },
    { 0x3aa920UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "netid_get_obj" },
    { 0x3941b0UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "conn_set_constr" },
    { 0x392520UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x54}, 8, "rm3_ref_internal" },
    { 0x393830UL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x74}, 8, "conn_add_constr" },
    { 0x393740UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c}, 8, "conn_add_query" },
    { 0x392b00UL, {0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x54, 0x41, 0x55}, 8, "rm3_bcast_destr" },
    { 0x3960f0UL, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c}, 8, "rm3_deref" },
    { 0x392790UL, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, "rm3_on_serialize" }
#endif
  };

  size_t i;
  uintptr_t o_frame = 0, o_dtor = 0, o_recv = 0, o_closed = 0;
  uintptr_t o_phys_add = 0, o_phys_rem = 0, o_phys_dtor = 0;

  *out_phys_defer = 0;

  /* Verify all 4 hook sites and all 22 helper RVAs BEFORE patching anything. */
#if FL_GAME_BUILD == 765779
  if (!sj_srv_verify_bytes(0x393ad0UL, sig_on_frame, sizeof(sig_on_frame), "RM3::OnFramePacket") ||
      !sj_srv_verify_bytes(0x392220UL, sig_rm3_dtor, sizeof(sig_rm3_dtor), "RM3::dtor") ||
      !sj_srv_verify_vtable_slot(0x540680UL, 0xb8 / 8, 0x39cbd0UL, "RakPeer::Receive") ||
      !sj_srv_verify_vtable_slot(0x4f4ad0UL, 0x38 / 8, 0x240350UL, "cNetworkRM::OnClosedConn")) {
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_verify_bytes(0x397890UL, sig_on_frame, sizeof(sig_on_frame), "RM3::OnFramePacket") ||
      !sj_srv_verify_bytes(0x395fe0UL, sig_rm3_dtor, sizeof(sig_rm3_dtor), "RM3::dtor") ||
      !sj_srv_verify_vtable_slot(0x545fe0UL, 0xb8 / 8, 0x3a0a70UL, "RakPeer::Receive") ||
      !sj_srv_verify_vtable_slot(0x4fa0a0UL, 0x38 / 8, 0x244d60UL, "cNetworkRM::OnClosedConn")) {
#else
  if (!sj_srv_verify_bytes(0x397890UL, sig_on_frame, sizeof(sig_on_frame), "RM3::OnFramePacket") ||
      !sj_srv_verify_bytes(0x395fe0UL, sig_rm3_dtor, sizeof(sig_rm3_dtor), "RM3::dtor") ||
      !sj_srv_verify_vtable_slot(0x545fe0UL, 0xb8 / 8, 0x3a0a70UL, "RakPeer::Receive") ||
      !sj_srv_verify_vtable_slot(0x4fa0d0UL, 0x38 / 8, 0x244da0UL, "cNetworkRM::OnClosedConn")) {
#endif
    return 0;
  }
  for (i = 0; i < sizeof(helpers) / sizeof(helpers[0]); i++) {
    /* Unified engine Opt 31 already verified & detoured rm3_bcast_destr / rm3_deref
       before sj_dst_opt_win64_install runs; skip redundant raw-prologue check. */
#if FL_GAME_BUILD == 765779
    if ((helpers[i].rva == 0x38ed40UL || helpers[i].rva == 0x392330UL) &&
#else
    if ((helpers[i].rva == 0x392b00UL || helpers[i].rva == 0x3960f0UL) &&
#endif
        sj_dst_opt_win64_server_rm3_deref_hooks_active()) {
      continue;
    }
    if (!sj_srv_verify_bytes(helpers[i].rva, helpers[i].sig, helpers[i].len, helpers[i].name))
      return 0;
  }

#if FL_GAME_BUILD == 765779
  g_rm3_check_flow        = (rm3_check_flow_fn)(g_opt_exe_base + 0x38d990UL);
  g_raknet_guid_init      = (raknet_guid_init_fn)(g_opt_exe_base + 0x38acb0UL);
  g_bs_init_default       = (bs_init_default_fn)(g_opt_exe_base + 0x38c3b0UL);
  g_bs_init_buf           = (bs_init_buf_fn)(g_opt_exe_base + 0x38c450UL);
  g_bs_dtor               = (bs_dtor_fn)(g_opt_exe_base + 0x38c510UL);
  g_bs_reset              = (bs_reset_fn)(g_opt_exe_base + 0x38c540UL);
  g_bs_read_bit           = (bs_read_bit_fn)(g_opt_exe_base + 0x38c570UL);
  g_bs_read_bits          = (bs_read_bits_fn)(g_opt_exe_base + 0x38c630UL);
  g_bs_ignore_bits        = (bs_ignore_bits_fn)(g_opt_exe_base + 0x38ccc0UL);
  g_bs_ignore_bytes       = (bs_ignore_bytes_fn)(g_opt_exe_base + 0x38ccd0UL);
  g_bs_read_bs            = (bs_read_bs_fn)(g_opt_exe_base + 0x38cfa0UL);
  g_bs_unread_bits        = (bs_unread_bits_fn)(g_opt_exe_base + 0x03e100UL);
  g_bs_read_u32           = (bs_read_u32_fn)(g_opt_exe_base + 0x03e5f0UL);
  g_bs_read_u64           = (bs_read_u64_fn)(g_opt_exe_base + 0x09e670UL);
  g_netid_get_obj         = (netid_get_obj_fn)(g_opt_exe_base + 0x3a6a80UL);
  g_conn_set_constr       = (conn_set_constr_fn)(g_opt_exe_base + 0x3903f0UL);
  g_rm3_ref_internal      = (rm3_ref_internal_fn)(g_opt_exe_base + 0x38e760UL);
  g_conn_add_constr       = (conn_add_constr_fn)(g_opt_exe_base + 0x38fa70UL);
  g_conn_add_query        = (conn_add_query_fn)(g_opt_exe_base + 0x38f980UL);
  g_rm3_bcast_destr       = (rm3_bcast_destr_fn)(g_opt_exe_base + 0x38ed40UL);
  g_rm3_deref             = (rm3_deref_fn)(g_opt_exe_base + 0x392330UL);
  g_rm3_on_serialize      = (rm3_on_serialize_fn)(g_opt_exe_base + 0x38e9d0UL);
  g_destruct_min_bits_ptr = (uint32_t *)(g_opt_exe_base + 0x5f8f30UL);
#elif FL_GAME_BUILD == 768513
  g_rm3_check_flow        = (rm3_check_flow_fn)(g_opt_exe_base + 0x391750UL);
  g_raknet_guid_init      = (raknet_guid_init_fn)(g_opt_exe_base + 0x38ea70UL);
  g_bs_init_default       = (bs_init_default_fn)(g_opt_exe_base + 0x390170UL);
  g_bs_init_buf           = (bs_init_buf_fn)(g_opt_exe_base + 0x390210UL);
  g_bs_dtor               = (bs_dtor_fn)(g_opt_exe_base + 0x3902d0UL);
  g_bs_reset              = (bs_reset_fn)(g_opt_exe_base + 0x390300UL);
  g_bs_read_bit           = (bs_read_bit_fn)(g_opt_exe_base + 0x390330UL);
  g_bs_read_bits          = (bs_read_bits_fn)(g_opt_exe_base + 0x3903f0UL);
  g_bs_ignore_bits        = (bs_ignore_bits_fn)(g_opt_exe_base + 0x390990UL);
  g_bs_ignore_bytes       = (bs_ignore_bytes_fn)(g_opt_exe_base + 0x3909a0UL);
  g_bs_read_bs            = (bs_read_bs_fn)(g_opt_exe_base + 0x390c70UL);
  g_bs_unread_bits        = (bs_unread_bits_fn)(g_opt_exe_base + 0x03f070UL);
  g_bs_read_u32           = (bs_read_u32_fn)(g_opt_exe_base + 0x042380UL);
  g_bs_read_u64           = (bs_read_u64_fn)(g_opt_exe_base + 0x042420UL);
  g_netid_get_obj         = (netid_get_obj_fn)(g_opt_exe_base + 0x3aa920UL);
  g_conn_set_constr       = (conn_set_constr_fn)(g_opt_exe_base + 0x3941b0UL);
  g_rm3_ref_internal      = (rm3_ref_internal_fn)(g_opt_exe_base + 0x392520UL);
  g_conn_add_constr       = (conn_add_constr_fn)(g_opt_exe_base + 0x393830UL);
  g_conn_add_query        = (conn_add_query_fn)(g_opt_exe_base + 0x393740UL);
  g_rm3_bcast_destr       = (rm3_bcast_destr_fn)(g_opt_exe_base + 0x392b00UL);
  g_rm3_deref             = (rm3_deref_fn)(g_opt_exe_base + 0x3960f0UL);
  g_rm3_on_serialize      = (rm3_on_serialize_fn)(g_opt_exe_base + 0x392790UL);
  g_destruct_min_bits_ptr = (uint32_t *)(g_opt_exe_base + 0x5fef70UL);
#else
  g_rm3_check_flow        = (rm3_check_flow_fn)(g_opt_exe_base + 0x391750UL);
  g_raknet_guid_init      = (raknet_guid_init_fn)(g_opt_exe_base + 0x38ea60UL);
  g_bs_init_default       = (bs_init_default_fn)(g_opt_exe_base + 0x390160UL);
  g_bs_init_buf           = (bs_init_buf_fn)(g_opt_exe_base + 0x390200UL);
  g_bs_dtor               = (bs_dtor_fn)(g_opt_exe_base + 0x3902c0UL);
  g_bs_reset              = (bs_reset_fn)(g_opt_exe_base + 0x3902f0UL);
  g_bs_read_bit           = (bs_read_bit_fn)(g_opt_exe_base + 0x390320UL);
  g_bs_read_bits          = (bs_read_bits_fn)(g_opt_exe_base + 0x3903e0UL);
  g_bs_ignore_bits        = (bs_ignore_bits_fn)(g_opt_exe_base + 0x390980UL);
  g_bs_ignore_bytes       = (bs_ignore_bytes_fn)(g_opt_exe_base + 0x390990UL);
  g_bs_read_bs            = (bs_read_bs_fn)(g_opt_exe_base + 0x390c70UL);
  g_bs_unread_bits        = (bs_unread_bits_fn)(g_opt_exe_base + 0x3f050UL);
  g_bs_read_u32           = (bs_read_u32_fn)(g_opt_exe_base + 0x42350UL);
  g_bs_read_u64           = (bs_read_u64_fn)(g_opt_exe_base + 0x423f0UL);
  g_netid_get_obj         = (netid_get_obj_fn)(g_opt_exe_base + 0x3aa920UL);
  g_conn_set_constr       = (conn_set_constr_fn)(g_opt_exe_base + 0x3941b0UL);
  g_rm3_ref_internal      = (rm3_ref_internal_fn)(g_opt_exe_base + 0x392520UL);
  g_conn_add_constr       = (conn_add_constr_fn)(g_opt_exe_base + 0x393830UL);
  g_conn_add_query        = (conn_add_query_fn)(g_opt_exe_base + 0x393740UL);
  g_rm3_bcast_destr       = (rm3_bcast_destr_fn)(g_opt_exe_base + 0x392b00UL);
  g_rm3_deref             = (rm3_deref_fn)(g_opt_exe_base + 0x3960f0UL);
  g_rm3_on_serialize      = (rm3_on_serialize_fn)(g_opt_exe_base + 0x392790UL);
  g_destruct_min_bits_ptr = (uint32_t *)(g_opt_exe_base + 0x5fef70UL);
#endif

#if FL_GAME_BUILD == 765779
  if (!sj_srv_install_detour(0x393ad0UL, sig_on_frame, sizeof(sig_on_frame), 5,
#else
  if (!sj_srv_install_detour(0x397890UL, sig_on_frame, sizeof(sig_on_frame), 5,
#endif
                             (uintptr_t)sj_on_frame_packet_hook, &o_frame,
                             "RM3::OnFramePacket")) {
    return 0;
  }
  g_orig_on_frame_packet = (rm3_on_frame_packet_fn)o_frame;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_install_detour(0x392220UL, sig_rm3_dtor, sizeof(sig_rm3_dtor), 6,
#else
  if (!sj_srv_install_detour(0x395fe0UL, sig_rm3_dtor, sizeof(sig_rm3_dtor), 6,
#endif
                             (uintptr_t)sj_rm3_dtor_hook, &o_dtor,
                             "RM3::dtor")) {
    return 0;
  }
  g_orig_rm3_dtor = (rm3_dtor_fn)o_dtor;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x540680UL, 0xb8 / 8, 0x39cbd0UL,
#else
  if (!sj_srv_patch_vtable_slot(0x545fe0UL, 0xb8 / 8, 0x3a0a70UL,
#endif
                                (uintptr_t)sj_rakpeer_receive_hook, &o_recv,
                                "RakPeer::Receive")) {
    return 0;
  }
  g_orig_rakpeer_receive = (rakpeer_receive_fn)o_recv;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x4f4ad0UL, 0x38 / 8, 0x240350UL,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_patch_vtable_slot(0x4fa0a0UL, 0x38 / 8, 0x244d60UL,
#else
  if (!sj_srv_patch_vtable_slot(0x4fa0d0UL, 0x38 / 8, 0x244da0UL,
#endif
                                (uintptr_t)sj_on_closed_conn_hook, &o_closed,
                                "cNetworkRM::OnClosedConn")) {
    return 0;
  }
  g_orig_on_closed_conn = (rm3_on_closed_conn_fn)o_closed;

  g_opt3_ready = 1;

  /* Verify & install PhysicsComponent deferral hooks so bodies constructed at
     (0,0,0) during multi-frame PHASE_CONSTRUCT don't stack in Bullet before
     PHASE_SERIALIZE positions them. Cleanup hooks (~PhysicsComponent inlines
     RemoveRigidBody!) are installed BEFORE AddRigidBody. */
#if FL_GAME_BUILD == 765779
  if (sj_srv_verify_bytes(0x0a4e90UL, sig_phys_add, sizeof(sig_phys_add), "Physics::AddRigidBody") &&
      sj_srv_verify_bytes(0x0a4f00UL, sig_phys_remove, sizeof(sig_phys_remove), "Physics::RemoveRigidBody") &&
      sj_srv_verify_bytes(0x0a53a0UL, sig_phys_dtor, sizeof(sig_phys_dtor), "Physics::~PhysicsComponent") &&
      sj_srv_verify_bytes(0x3dcb40UL, sig_bt_set_com, sizeof(sig_bt_set_com), "btRigidBody::setComXform")) {
    g_bt_set_com_xform = (bt_set_com_xform_fn)(g_opt_exe_base + 0x3dcb40UL);
    if (sj_srv_install_detour(0x0a4f00UL, sig_phys_remove, sizeof(sig_phys_remove), 6,
#elif FL_GAME_BUILD == 768513
  if (sj_srv_verify_bytes(0x0a7ee0UL, sig_phys_add, sizeof(sig_phys_add), "Physics::AddRigidBody") &&
      sj_srv_verify_bytes(0x0a7f60UL, sig_phys_remove, sizeof(sig_phys_remove), "Physics::RemoveRigidBody") &&
      sj_srv_verify_bytes(0x0ab4d0UL, sig_phys_dtor, sizeof(sig_phys_dtor), "Physics::~PhysicsComponent") &&
      sj_srv_verify_bytes(0x3e0830UL, sig_bt_set_com, sizeof(sig_bt_set_com), "btRigidBody::setComXform")) {
    g_bt_set_com_xform = (bt_set_com_xform_fn)(g_opt_exe_base + 0x3e0830UL);
    if (sj_srv_install_detour(0x0a7f60UL, sig_phys_remove, sizeof(sig_phys_remove), 6,
#else
  if (sj_srv_verify_bytes(0xa7ed0UL, sig_phys_add, sizeof(sig_phys_add), "Physics::AddRigidBody") &&
      sj_srv_verify_bytes(0xa7f50UL, sig_phys_remove, sizeof(sig_phys_remove), "Physics::RemoveRigidBody") &&
      sj_srv_verify_bytes(0x0ab4d0UL, sig_phys_dtor, sizeof(sig_phys_dtor), "Physics::~PhysicsComponent") &&
      sj_srv_verify_bytes(0x3e07e0UL, sig_bt_set_com, sizeof(sig_bt_set_com), "btRigidBody::setComXform")) {
    g_bt_set_com_xform = (bt_set_com_xform_fn)(g_opt_exe_base + 0x3e07e0UL);
    if (sj_srv_install_detour(0xa7f50UL, sig_phys_remove, sizeof(sig_phys_remove), 6,
#endif
                              (uintptr_t)sj_phys_remove_rigid_body_hook, &o_phys_rem,
                              "Physics::RemoveRigidBody")) {
      g_orig_phys_remove_body = (phys_rigid_body_fn)o_phys_rem;
#if FL_GAME_BUILD == 765779
      if (sj_srv_install_detour(0x0a53a0UL, sig_phys_dtor, sizeof(sig_phys_dtor), 6,
#else
      if (sj_srv_install_detour(0x0ab4d0UL, sig_phys_dtor, sizeof(sig_phys_dtor), 6,
#endif
                                (uintptr_t)sj_phys_dtor_hook, &o_phys_dtor,
                                "Physics::~PhysicsComponent")) {
        g_orig_phys_dtor = (phys_dtor_fn)o_phys_dtor;
#if FL_GAME_BUILD == 765779
        if (sj_srv_install_detour(0x0a4e90UL, sig_phys_add, sizeof(sig_phys_add), 6,
#elif FL_GAME_BUILD == 768513
        if (sj_srv_install_detour(0x0a7ee0UL, sig_phys_add, sizeof(sig_phys_add), 6,
#else
        if (sj_srv_install_detour(0xa7ed0UL, sig_phys_add, sizeof(sig_phys_add), 6,
#endif
                                  (uintptr_t)sj_phys_add_rigid_body_hook, &o_phys_add,
                                  "Physics::AddRigidBody")) {
          g_orig_phys_add_body = (phys_rigid_body_fn)o_phys_add;
          g_opt3_phys_defer = 1;
          *out_phys_defer = 1;
        }
      }
    }
  }

  return 1;
}

/* =========================================================================
** Local SSE2 Matrix4x4::Multiply Helper (used by Opt 7 Bloom Occluder Culling;
** engine-wide Matrix4x4 detours are owned by sj_dst_opt_win64_engine_init).
** ========================================================================= */

static float *sj_mat4_mul_win64(float *out, const float *a, const float *b)
{
  /* Row-major 4x4 multiply: out[i][j] = sum_k a[i][k] * b[k][j].
     Unaligned SSE2 loads/stores with all 4 output rows computed before
     writing so out == a, out == b, and out == a == b are 100% safe. */
  __m128 b0 = _mm_loadu_ps(b + 0);
  __m128 b1 = _mm_loadu_ps(b + 4);
  __m128 b2 = _mm_loadu_ps(b + 8);
  __m128 b3 = _mm_loadu_ps(b + 12);

  __m128 a0 = _mm_loadu_ps(a + 0);
  __m128 a1 = _mm_loadu_ps(a + 4);
  __m128 a2 = _mm_loadu_ps(a + 8);
  __m128 a3 = _mm_loadu_ps(a + 12);

  __m128 r0 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a0, a0, _MM_SHUFFLE(3,3,3,3)), b3));

  __m128 r1 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a1, a1, _MM_SHUFFLE(3,3,3,3)), b3));

  __m128 r2 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a2, a2, _MM_SHUFFLE(3,3,3,3)), b3));

  __m128 r3 = _mm_add_ps(
      _mm_add_ps(
          _mm_add_ps(_mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(0,0,0,0)), b0),
                     _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(1,1,1,1)), b1)),
          _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(2,2,2,2)), b2)),
      _mm_mul_ps(_mm_shuffle_ps(a3, a3, _MM_SHUFFLE(3,3,3,3)), b3));

  _mm_storeu_ps(out + 0, r0);
  _mm_storeu_ps(out + 4, r1);
  _mm_storeu_ps(out + 8, r2);
  _mm_storeu_ps(out + 12, r3);
  return out;
}

/* =========================================================================
** Client Opt 3 Session Callback (invoked from Unified Engine UpdateGC hook)
**   - Tracks live (cSimulation*, lua_State*) for Opt 3 pacing (decoupled from
**     STARVEJIT_DST_JIT_FRAME_BUDGET).
** ========================================================================= */

static void sj_client_on_sim_update_gc(void *sim, lua_State *L)
{
  sj_pace_reset_frame_budget();
  if (!sim)
    return;
  if (L) {
    g_pace_sim = sim;
    g_pace_sim_L = L;
    if (g_opt3_ready && g_pace_join_complete && sj_is_pure_client() &&
        !sj_client_has_local_player()) {
      sj_pace_reset_join_state();
    }
  } else if (g_pace_sim == sim) {
    sj_pace_clear_sim_ref();
  }
}

/* =========================================================================
** Opt 7: 100%-Bit-Identical Bloom Occluder Culling
** ========================================================================= */

typedef void           (*set_render_target_fn)(void *renderer, int32_t rt_handle, int32_t clear_mode);
typedef const float   *(*get_matrix_fn)(void *renderer, int32_t idx);
typedef uint8_t        (*does_anim_bloom_fn)(void *anim_data);
typedef void           (*drawable_render_fn)(void *self, void *renderer, void *a3,
                                             void *a4, void *a5, uintptr_t a6);

static set_render_target_fn g_orig_set_render_target = NULL;
static get_matrix_fn        g_get_matrix = NULL;
static does_anim_bloom_fn   g_does_anim_bloom = NULL;
static drawable_render_fn   g_orig_anim_render = NULL;
static drawable_render_fn   g_orig_vfx_render = NULL;
static drawable_render_fn   g_orig_image_render = NULL;

static SjBloomState g_bloom;

/* Lazily compute PV = P * V for the current camera/view on the renderer's
   matrix stack (renderer+0x870 = depth, +0x874 = view_id stack). Never calls
   GetMatrix when depth == 0 (avoids engine assert inside SetRenderTarget). */
static int sj_bloom_ensure_pv(void *renderer)
{
  const uint8_t *r = (const uint8_t *)renderer;
  uint32_t depth;
  int32_t view_id;
  const float *P;
  const float *V;

  if (!r || !g_get_matrix) {
    g_bloom.fullscreen = 1;
    return 0;
  }
  depth = *(const uint32_t *)(r + 0x870);
  if (depth == 0 || depth > 32U) {
    g_bloom.fullscreen = 1;
    return 0;
  }
  view_id = *(const int32_t *)(r + 0x874 + (size_t)(depth - 1U) * 4U);
  if (g_bloom.pv_valid && g_bloom.last_view_id == view_id)
    return 1;

  P = g_get_matrix(renderer, 1);
  V = g_get_matrix(renderer, 0);
  if (!P || !V) {
    g_bloom.fullscreen = 1;
    return 0;
  }
  sj_mat4_mul_win64(g_bloom.pv, P, V);
  g_bloom.last_view_id = view_id;
  g_bloom.pv_valid = 1;
  return 1;
}

static void sj_set_render_target_hook(void *renderer, int32_t rt_handle, int32_t clear_mode)
{
  if (renderer && *(const uint32_t *)((const uint8_t *)renderer + 0x938) == 1U)
    sj_bloom_reset(&g_bloom);
  g_orig_set_render_target(renderer, rt_handle, clear_mode);
}

static void sj_anim_render_bloom_hook(void *self, void *renderer, void *a3,
                                      void *a4, void *a5, uintptr_t a6)
{
  fl_render_count(&fl_bloom_draw);
  if (renderer && self &&
      *(const uint32_t *)((const uint8_t *)renderer + 0x938) == 1U) {
    const uint8_t *d = (const uint8_t *)self;
    int is_bloomer =
      (*(const float *)(d + 0xa8) != 0.0f) ||
      (d[0x1c3] != 0) ||
      (*(const int32_t *)(d + 0xd0) != -1) ||
      (*(const uint64_t *)(d + 0x1f8) != 0 && g_does_anim_bloom(self) != 0);

    if (is_bloomer) {
      if (!g_bloom.fullscreen && sj_bloom_ensure_pv(renderer)) {
        const float *m = (const float *)(d + 0x18);
        float he = 8.0f * sj_bloom_mat4_max_scale(m);
        float cx = m[3], cy = m[7], cz = m[11];
        sj_bloom_add_world_aabb(&g_bloom, g_bloom.pv,
                                cx - he, cy - he, cz - he,
                                cx + he, cy + he, cz + he);
      }
    } else if (d[0x131] == 0) { /* mDepthWrite == 0 */
      if (g_bloom.count == 0 && !g_bloom.fullscreen) {
        fl_render_count(&fl_bloom_skip);
        return;
      }
      if (!g_bloom.fullscreen && sj_bloom_ensure_pv(renderer)) {
        const float *m = (const float *)(d + 0x18);
        float he = 6.0f * sj_bloom_mat4_max_scale(m);
        float cx = m[3], cy = m[7], cz = m[11];
        SjBloomRect rect;
        if (sj_bloom_project_aabb(g_bloom.pv,
                                  cx - he, cy - he, cz - he,
                                  cx + he, cy + he, cz + he, &rect)) {
          if (!sj_bloom_overlaps_any(&g_bloom, &rect)) {
            fl_render_count(&fl_bloom_skip); return;
          }
        }
      }
    }
  }
  g_orig_anim_render(self, renderer, a3, a4, a5, a6);
}

static void sj_vfx_render_bloom_hook(void *self, void *renderer, void *a3,
                                     void *a4, void *a5, uintptr_t a6)
{
  if (renderer && self && !g_bloom.fullscreen &&
      *(const uint32_t *)((const uint8_t *)renderer + 0x938) == 1U) {
    const uint8_t *d = (const uint8_t *)self;
    const uint8_t *vfx_def = *(const uint8_t *const *)(d + 0x60);
    uint32_t num = *(const uint32_t *)(d + 0x6c);

    if (vfx_def && vfx_def[0x42] != 0 && num != 0) {
      /* Verified at 0x1400b4a64 / 0x1400b4c72: [self+0x80] is AoS float[3*num]
         particle positions; vfx_def[0x41] selects emitter-local space ([self+0x18]). */
      const float *pos = *(const float *const *)(d + 0x80);
      if (!pos || num > 4096U || !sj_bloom_ensure_pv(renderer)) {
        g_bloom.fullscreen = 1;
      } else {
        float minx = pos[0], maxx = pos[0];
        float miny = pos[1], maxy = pos[1];
        float minz = pos[2], maxz = pos[2];
        uint32_t i;
        float pv_local[16];
        const float *pv_use = g_bloom.pv;

        for (i = 1; i < num; i++) {
          float px = pos[i * 3U + 0U];
          float py = pos[i * 3U + 1U];
          float pz = pos[i * 3U + 2U];
          if (px < minx) minx = px;
          if (px > maxx) maxx = px;
          if (py < miny) miny = py;
          if (py > maxy) maxy = py;
          if (pz < minz) minz = pz;
          if (pz > maxz) maxz = pz;
        }
        if (vfx_def[0x41] != 0) {
          sj_mat4_mul_win64(pv_local, g_bloom.pv, (const float *)(d + 0x18));
          pv_use = pv_local;
        }
        sj_bloom_add_world_aabb(&g_bloom, pv_use,
                                minx - 2.5f, miny - 2.5f, minz - 2.5f,
                                maxx + 2.5f, maxy + 2.5f, maxz + 2.5f);
      }
    }
  }
  g_orig_vfx_render(self, renderer, a3, a4, a5, a6);
}

static void sj_image_render_bloom_hook(void *self, void *renderer, void *a3,
                                       void *a4, void *a5, uintptr_t a6)
{
  if (renderer && self && !g_bloom.fullscreen &&
      *(const uint32_t *)((const uint8_t *)renderer + 0x938) == 1U) {
    const uint8_t *img_def = *(const uint8_t *const *)((const uint8_t *)self + 0x18);
    if (img_def && img_def[0x35] != 0)
      g_bloom.fullscreen = 1;
  }
  g_orig_image_render(self, renderer, a3, a4, a5, a6);
}

static int sj_install_opt7_bloom_cull(void)
{
  static const uint8_t sig_set_rt[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48
  };
  static const uint8_t sig_get_mat[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xec, 0x20, 0x83, 0xb9, 0x70, 0x08, 0x00, 0x00
  };
  static const uint8_t sig_bloom_sym[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
  };
  uintptr_t o_rt = 0, o_anim = 0, o_vfx = 0, o_img = 0;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_verify_bytes(0x379fb0UL, sig_set_rt, sizeof(sig_set_rt), "SetRenderTarget") ||
      !sj_srv_verify_bytes(0x01e6e0UL, sig_get_mat, sizeof(sig_get_mat), "GetMatrix") ||
      !sj_srv_verify_bytes(0x0f2f80UL, sig_bloom_sym, sizeof(sig_bloom_sym), "DoesAnimHaveAnyBloomingSymbol") ||
      !sj_srv_verify_vtable_slot(0x4d1350UL, 0, 0x0f4080UL, "cRenderAnimData::Render") ||
      !sj_srv_verify_vtable_slot(0x4ccfe0UL, 0, 0x0b4910UL, "cVFXEffect::Render") ||
      !sj_srv_verify_vtable_slot(0x4cff90UL, 0, 0x0e4700UL, "cImageDrawable::Render")) {
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_verify_bytes(0x37dc10UL, sig_set_rt, sizeof(sig_set_rt), "SetRenderTarget") ||
      !sj_srv_verify_bytes(0x01e760UL, sig_get_mat, sizeof(sig_get_mat), "GetMatrix") ||
      !sj_srv_verify_bytes(0x0dc860UL, sig_bloom_sym, sizeof(sig_bloom_sym), "DoesAnimHaveAnyBloomingSymbol") ||
      !sj_srv_verify_vtable_slot(0x4d5110UL, 0, 0x0ddb90UL, "cRenderAnimData::Render") ||
      !sj_srv_verify_vtable_slot(0x4d22c0UL, 0, 0x0b7e90UL, "cVFXEffect::Render") ||
      !sj_srv_verify_vtable_slot(0x4d5530UL, 0, 0x0f0650UL, "cImageDrawable::Render")) {
#else
  if (!sj_srv_verify_bytes(0x37dc00UL, sig_set_rt, sizeof(sig_set_rt), "SetRenderTarget") ||
      !sj_srv_verify_bytes(0x1e750UL, sig_get_mat, sizeof(sig_get_mat), "GetMatrix") ||
      !sj_srv_verify_bytes(0xdc870UL, sig_bloom_sym, sizeof(sig_bloom_sym), "DoesAnimHaveAnyBloomingSymbol") ||
      !sj_srv_verify_vtable_slot(0x4d5120UL, 0, 0xddba0UL, "cRenderAnimData::Render") ||
      !sj_srv_verify_vtable_slot(0x4d22d0UL, 0, 0x0b7e90UL, "cVFXEffect::Render") ||
      !sj_srv_verify_vtable_slot(0x4d5540UL, 0, 0x0f0650UL, "cImageDrawable::Render")) {
#endif
    return 0;
  }

  sj_bloom_reset(&g_bloom);
#if FL_GAME_BUILD == 765779
  g_get_matrix      = (get_matrix_fn)(g_opt_exe_base + 0x01e6e0UL);
  g_does_anim_bloom = (does_anim_bloom_fn)(g_opt_exe_base + 0x0f2f80UL);
#elif FL_GAME_BUILD == 768513
  g_get_matrix      = (get_matrix_fn)(g_opt_exe_base + 0x01e760UL);
  g_does_anim_bloom = (does_anim_bloom_fn)(g_opt_exe_base + 0x0dc860UL);
#else
  g_get_matrix      = (get_matrix_fn)(g_opt_exe_base + 0x1e750UL);
  g_does_anim_bloom = (does_anim_bloom_fn)(g_opt_exe_base + 0xdc870UL);
#endif

#if FL_GAME_BUILD == 765779
  if (!sj_srv_install_detour(0x379fb0UL, sig_set_rt, sizeof(sig_set_rt), 5,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_install_detour(0x37dc10UL, sig_set_rt, sizeof(sig_set_rt), 5,
#else
  if (!sj_srv_install_detour(0x37dc00UL, sig_set_rt, sizeof(sig_set_rt), 5,
#endif
                             (uintptr_t)sj_set_render_target_hook, &o_rt,
                             "SetRenderTarget")) {
    return 0;
  }
  g_orig_set_render_target = (set_render_target_fn)o_rt;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x4ccfe0UL, 0, 0x0b4910UL,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_patch_vtable_slot(0x4d22c0UL, 0, 0x0b7e90UL,
#else
  if (!sj_srv_patch_vtable_slot(0x4d22d0UL, 0, 0x0b7e90UL,
#endif
                                (uintptr_t)sj_vfx_render_bloom_hook, &o_vfx,
                                "cVFXEffect::Render")) {
    return 0;
  }
  g_orig_vfx_render = (drawable_render_fn)o_vfx;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x4cff90UL, 0, 0x0e4700UL,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_patch_vtable_slot(0x4d5530UL, 0, 0x0f0650UL,
#else
  if (!sj_srv_patch_vtable_slot(0x4d5540UL, 0, 0x0f0650UL,
#endif
                                (uintptr_t)sj_image_render_bloom_hook, &o_img,
                                "cImageDrawable::Render")) {
    return 0;
  }
  g_orig_image_render = (drawable_render_fn)o_img;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x4d1350UL, 0, 0x0f4080UL,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_patch_vtable_slot(0x4d5110UL, 0, 0x0ddb90UL,
#else
  if (!sj_srv_patch_vtable_slot(0x4d5120UL, 0, 0xddba0UL,
#endif
                                (uintptr_t)sj_anim_render_bloom_hook, &o_anim,
                                "cRenderAnimData::Render")) {
    return 0;
  }
  g_orig_anim_render = (drawable_render_fn)o_anim;

  return 1;
}

/* =========================================================================
** Opt 8: GLES2 Uniform Value Cache + Hash-Slot Cache + fastanim_bones Trim
** ========================================================================= */

typedef void (*gl_use_program_fn)(uint32_t program);
typedef void (*gl_uniform1f_fn)(int32_t location, float v0);
typedef void (*gl_uniform_fv_fn)(int32_t location, int32_t count, const float *value);
typedef void (*gl_uniform_mat_fv_fn)(int32_t location, int32_t count,
                                     uint8_t transpose, const float *value);

typedef void (*apply_uniform_list_fn)(void *stage, void *defs_vec,
                                      void *utable, void *render_state);
typedef void (*apply_uniforms_fn)(void *shader, void *utable, void *render_state);

typedef void (*draw_anim_frame_fn)(
  void *a1, const uint8_t *frame, uintptr_t a3, uintptr_t a4,
  uintptr_t a5,  uintptr_t a6,  uintptr_t a7,  uintptr_t a8,
  uintptr_t a9,  uintptr_t a10, uintptr_t a11, uintptr_t a12,
  uintptr_t a13, uintptr_t a14, uintptr_t a15, uintptr_t a16,
  uintptr_t a17, uintptr_t a18, uintptr_t a19, uintptr_t a20,
  uintptr_t a21, uintptr_t a22, uintptr_t a23, uintptr_t a24,
  uintptr_t a25, uintptr_t a26);

static gl_use_program_fn    *g_iat_glUseProgram = NULL;
static gl_uniform1f_fn      *g_iat_glUniform1f = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform1fv = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform2fv = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform3fv = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform4fv = NULL;
static gl_uniform_mat_fv_fn *g_iat_glUniformMatrix2fv = NULL;
static gl_uniform_mat_fv_fn *g_iat_glUniformMatrix3fv = NULL;
static gl_uniform_mat_fv_fn *g_iat_glUniformMatrix4fv = NULL;

static apply_uniform_list_fn g_orig_apply_uniform_list = NULL;
static apply_uniforms_fn     g_orig_apply_uniforms = NULL;
static draw_anim_frame_fn    g_orig_draw_anim_frame = NULL;

static SjUniformValCache  g_uc_val_cache;
static SjUniformSlotCache g_uc_slot_cache;
#include "render130.inc"

static inline int sj_get_fastanim_bone_count(void)
{
  if (g_fastanim_tls_idx == TLS_OUT_OF_INDEXES)
    return 0;
  return (int)(intptr_t)TlsGetValue(g_fastanim_tls_idx);
}

static inline void sj_set_fastanim_bone_count(int count)
{
  if (g_fastanim_tls_idx != TLS_OUT_OF_INDEXES)
    TlsSetValue(g_fastanim_tls_idx, (LPVOID)(intptr_t)count);
}

#include "scenery.inc"
#include "mesh.inc"
static void sj_draw_anim_frame_hook(
  void *a1, const uint8_t *frame, uintptr_t a3, uintptr_t a4,
  uintptr_t a5,  uintptr_t a6,  uintptr_t a7,  uintptr_t a8,
  uintptr_t a9,  uintptr_t a10, uintptr_t a11, uintptr_t a12,
  uintptr_t a13, uintptr_t a14, uintptr_t a15, uintptr_t a16,
  uintptr_t a17, uintptr_t a18, uintptr_t a19, uintptr_t a20,
  uintptr_t a21, uintptr_t a22, uintptr_t a23, uintptr_t a24,
  uintptr_t a25, uintptr_t a26)
{
  int prev = sj_get_fastanim_bone_count();
  uint64_t start=__atomic_load_n(&fl_uniforms,__ATOMIC_RELAXED);
  ++fl_anim_nesting;
  int next = 0;

  if (frame) {
    uint32_t n = *(const uint32_t *)(frame + 0x20);
    next = sj_fastanim_bone_vec4_count_from_n(n);
  }
  sj_set_fastanim_bone_count(next);
  if(!__atomic_load_n(&mx_enabled,__ATOMIC_ACQUIRE) || !mx_frame(1u,MX_PASS(frame)))
    g_orig_draw_anim_frame(a1, frame, a3, a4,
                         a5, a6, a7, a8, a9, a10, a11, a12,
                         a13, a14, a15, a16, a17, a18, a19, a20,
                         a21, a22, a23, a24, a25, a26);
  sj_set_fastanim_bone_count(prev);
  fl_render_count(&fl_anim_draws);
  if(--fl_anim_nesting==0)
    fl_graphics_add(&fl_anim_uniforms,__atomic_load_n(&fl_uniforms,__ATOMIC_RELAXED)-start);
}

static void sj_apply_uniform_list_opt(const void *shader, uint32_t gl_prog,
                                      uint8_t *stage, uint8_t *defs_vec,
                                      uint8_t *utable, void *render_state)
{
  const uint32_t *idx_it  = *(const uint32_t *const *)(stage + 0x40);
  const uint32_t *idx_end = *(const uint32_t *const *)(stage + 0x48);
  const uint8_t *defs_base;
  uint32_t num_buckets;
  const uint8_t *const *buckets;
  uint8_t *stacks_begin;
  uint8_t *stacks_end;
  uint32_t num_slots;

  if (idx_it == idx_end)
    return;

  defs_base    = *(const uint8_t *const *)(defs_vec + 0x08);
  num_buckets  = *(const uint32_t *)(utable + 0x8018);
  buckets      = *(const uint8_t *const *const *)(utable + 0x8010);
  stacks_begin = *(uint8_t **)(utable + 0x8388);
  stacks_end   = *(uint8_t **)(utable + 0x8390);

  if (!defs_base || num_buckets == 0 || !buckets ||
      !stacks_begin || stacks_end < stacks_begin) {
    g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
    return;
  }

  num_slots = (uint32_t)((size_t)(stacks_end - stacks_begin) / 0x90U);
  if (fl_render_fast)
    fl_validate_hints(&fl_render_hints,&g_uc_slot_cache,utable,stacks_begin,buckets,num_buckets,num_slots);
  else
    sj_uc_slot_validate_table(&g_uc_slot_cache, utable, num_slots);

  for (; idx_it != idx_end; idx_it++) {
    uint32_t u_idx = *idx_it;
    const uint8_t *def = defs_base + (size_t)u_idx * 0x48U;
    uint8_t *b_begin = *(uint8_t **)(def + 0x30);
    uint8_t *b_end   = *(uint8_t **)(def + 0x38);
    int32_t type = *(const int32_t *)(def + 0x00);
    uint8_t *b;

    if (b_end <= b_begin)
      continue;

    for (b = b_begin; b < b_end; b += 0x18U) {
      uint32_t hash = *(const uint32_t *)(b + 0x00);
      uint32_t slot_idx = 0;
      const uint8_t *st;
      uint32_t depth;
      const uint8_t *top;
      uint32_t ver, prev_ver;
      const float *data;
      int32_t gl_loc;
      int force_upload;
      int32_t count;
      size_t byte_size;

      FlSlotHint *hint = NULL;
      if(fl_render_fast) {
        hint=fl_hint_for(&fl_render_hints,hash);
        if(hint->key==fl_hint_key(g_uc_slot_cache.gen,hash) &&
           hint->offset < (size_t)num_slots*0x90U) {
          st=stacks_begin+hint->offset;
          goto check_depth;
        }
      }
      if (!sj_uc_slot_lookup(&g_uc_slot_cache, hash, num_slots, &slot_idx)) {
        uint32_t bkt = hash % num_buckets;
        const uint8_t *node = buckets[bkt];
        const uint8_t *end_sentinel = buckets[num_buckets];

        while (node != NULL) {
          if (*(const uint32_t *)(node + 0x00) == hash)
            break;
          node = *(const uint8_t *const *)(node + 0x08);
        }
        if (node == NULL || node == end_sentinel) {
          g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
          return;
        }
        slot_idx = *(const uint32_t *)(node + 0x04);
        if (slot_idx >= num_slots) {
          g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
          return;
        }
        sj_uc_slot_insert(&g_uc_slot_cache, hash, slot_idx);
      }

      st = stacks_begin + (size_t)slot_idx * 0x90U;
      if(hint) {
        hint->key=fl_hint_key(g_uc_slot_cache.gen,hash);
        hint->offset=(size_t)slot_idx*0x90U;
      }
check_depth:
      depth = *(const uint32_t *)(st + 0x88);
      if (depth == 0) {
        g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
        return;
      }

      top = (st + 0x08) + ((size_t)(depth - 1U) << 4);
      ver = *(const uint32_t *)(top + 0x00);
      prev_ver = *(uint32_t *)(b + 0x10);
      if (prev_ver == ver)
        continue;

      *(uint32_t *)(b + 0x10) = ver;
      data = *(const float *const *)(top + 0x08);
      gl_loc = *(const int32_t *)(b + 0x14);
      force_upload = (prev_ver == 0U || prev_ver == 0xffffffffU);

      switch (type) {
      case 0:
      case 1:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 4U, force_upload)) {
          (*g_iat_glUniform1f)(gl_loc, data[0]);
        }
        break;

      case 2: {
        intptr_t diff = *(const uint8_t *const *)(def + 0x18) -
                        *(const uint8_t *const *)(def + 0x10);
        count = (int32_t)(diff / 24);
        if (count < 1) count = 1;
        byte_size = (size_t)count * 8U;
        if (byte_size > 64U ||
            !sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, byte_size, force_upload)) {
          (*g_iat_glUniform2fv)(gl_loc, count, data);
        }
        break;
      }

      case 3: {
        intptr_t diff = *(const uint8_t *const *)(def + 0x18) -
                        *(const uint8_t *const *)(def + 0x10);
        count = (int32_t)(diff / 24);
        if (count < 1) count = 1;
        byte_size = (size_t)count * 12U;
        if (byte_size > 64U ||
            !sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, byte_size, force_upload)) {
          (*g_iat_glUniform3fv)(gl_loc, count, data);
        }
        break;
      }

      case 4: {
        intptr_t diff = *(const uint8_t *const *)(def + 0x18) -
                        *(const uint8_t *const *)(def + 0x10);
        count = (int32_t)(diff / 24);
        if (count < 1) count = 1;
        if (hash == SJ_FASTANIM_BONES_HASH) {
          int32_t trimmed = sj_fastanim_trim_count(count, sj_get_fastanim_bone_count());
          if(trimmed<count) fl_render_count(&fl_trimmed);
          if(fl_anim_nesting) {
            fl_render_count(&fl_bone_calls);
            fl_graphics_add(&fl_bone_sent,(unsigned)trimmed);
            fl_graphics_add(&fl_bone_requested,(unsigned)count);
          }
          (*g_iat_glUniform4fv)(gl_loc, trimmed, data);
        } else {
          byte_size = (size_t)count * 16U;
          if (byte_size > 64U ||
              !sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                          gl_prog, gl_loc, (uint16_t)type,
                                          data, byte_size, force_upload)) {
            (*g_iat_glUniform4fv)(gl_loc, count, data);
          }
        }
        break;
      }

      case 5:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 4U, force_upload)) {
          (*g_iat_glUniform1fv)(gl_loc, 1, data);
        }
        break;

      case 6:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 16U, force_upload)) {
          (*g_iat_glUniform2fv)(gl_loc, 2, data);
        }
        break;

      case 7:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 36U, force_upload)) {
          (*g_iat_glUniform3fv)(gl_loc, 3, data);
        }
        break;

      case 8:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 64U, force_upload)) {
          (*g_iat_glUniform4fv)(gl_loc, 4, data);
        }
        break;

      case 10:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 16U, force_upload)) {
          (*g_iat_glUniformMatrix2fv)(gl_loc, 1, 1, data);
        }
        break;

      case 15:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 36U, force_upload)) {
          (*g_iat_glUniformMatrix3fv)(gl_loc, 1, 1, data);
        }
        break;

      case 20:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 64U, force_upload)) {
          (*g_iat_glUniformMatrix4fv)(gl_loc, 1, 0, data);
        }
        break;

      default:
        /* Restore version so original ApplyUniformList handles error path. */
        *(uint32_t *)(b + 0x10) = prev_ver;
        g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
        return;
      }
    }
  }
}

#include "material.inc"
static void sj_apply_uniforms_hook(void *shader, void *utable, void *render_state)
{
  fl_render_count(&fl_uniforms);
  fl_render_boundary();
  uint8_t *s = (uint8_t *)shader;
  uint8_t *rs = (uint8_t *)render_state;
  uint32_t gl_prog;

  if (!s || !utable || !rs) {
    g_orig_apply_uniforms(shader, utable, render_state);
    return;
  }

  gl_prog = *(const uint32_t *)(s + 0xec);
  if (*(uint32_t *)(rs + 0x18) != *(const uint32_t *)(rs + 0x1c)) {
    (*g_iat_glUseProgram)(gl_prog);
    *(uint32_t *)(rs + 0x18) = *(const uint32_t *)(rs + 0x1c);
  }

  if(fl_anim_nesting && fl_render_fast &&
     fl_material_stage(shader,gl_prog,s+8,s+0x60,s+0x158,utable,render_state))
      goto mx_final_shader;
  sj_apply_uniform_list_opt(shader, gl_prog, s + 0x08, s + 0x158,
                            (uint8_t *)utable, render_state);
  sj_apply_uniform_list_opt(shader, gl_prog, s + 0x60, s + 0x158,
                            (uint8_t *)utable, render_state);
mx_final_shader:
  if(mx_state.want)mx_get_material(gl_prog,shader,*(const void**)(s+0x160));
}

static int sj_install_opt8_uniform_cache(int *out_bones_trim)
{
  static const uint8_t sig_apply_uniforms[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
  };
  static const uint8_t sig_apply_list[16] = {
    0x48, 0x8b, 0xc4, 0x4c, 0x89, 0x40, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x53, 0x57, 0x48, 0x81, 0xec
  };
  static const uint8_t sig_draw_anim[16] = {
    0x4c, 0x89, 0x4c, 0x24, 0x20, 0x4c, 0x89, 0x44,
    0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48
  };
  uintptr_t o_apply = 0, o_apply2 = 0, o_draw = 0;

  *out_bones_trim = 0;

#if FL_GAME_BUILD == 765779
  if (!sj_srv_verify_bytes(0x387610UL, sig_apply_uniforms, sizeof(sig_apply_uniforms), "cShader::ApplyUniforms") ||
      !sj_srv_verify_bytes(0x386f90UL, sig_apply_list, sizeof(sig_apply_list), "cShader::ApplyUniformList") ||
      !sj_srv_verify_vtable_slot(0x53f988UL, 0, 0x387610UL, "cShader::ApplyUniforms_vt1")) {
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_verify_bytes(0x38b100UL, sig_apply_uniforms, sizeof(sig_apply_uniforms), "cShader::ApplyUniforms") ||
      !sj_srv_verify_bytes(0x38aa80UL, sig_apply_list, sizeof(sig_apply_list), "cShader::ApplyUniformList") ||
      !sj_srv_verify_vtable_slot(0x5452e8UL, 0, 0x38b100UL, "cShader::ApplyUniforms_vt1")) {
#else
  if (!sj_srv_verify_bytes(0x38b0f0UL, sig_apply_uniforms, sizeof(sig_apply_uniforms), "cShader::ApplyUniforms") ||
      !sj_srv_verify_bytes(0x38aa70UL, sig_apply_list, sizeof(sig_apply_list), "cShader::ApplyUniformList") ||
      !sj_srv_verify_vtable_slot(0x5452e8UL, 0, 0x38b0f0UL, "cShader::ApplyUniforms_vt1")) {
#endif
    return 0;
  }

#if FL_GAME_BUILD == 765779
  g_iat_glUniform1f        = (gl_uniform1f_fn *)(g_opt_exe_base + 0x4bb590UL);
  g_iat_glUniform2fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4bb598UL);
  g_iat_glUniform3fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4bb5a0UL);
  g_iat_glUniform4fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4bb5a8UL);
  g_iat_glUniformMatrix2fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + 0x4bb5b0UL);
  g_iat_glUniformMatrix3fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + 0x4bb5b8UL);
  g_iat_glUniformMatrix4fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + 0x4bb5c0UL);
  g_iat_glUniform1fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4bb5c8UL);
  g_iat_glUseProgram       = (gl_use_program_fn *)(g_opt_exe_base + 0x4bb628UL);
#else
  g_iat_glUniform1f        = (gl_uniform1f_fn *)(g_opt_exe_base + 0x4c0588UL);
  g_iat_glUniform2fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4c0590UL);
  g_iat_glUniform3fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4c0598UL);
  g_iat_glUniform4fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4c05a0UL);
  g_iat_glUniformMatrix2fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + 0x4c05a8UL);
  g_iat_glUniformMatrix3fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + 0x4c05b0UL);
  g_iat_glUniformMatrix4fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + 0x4c05b8UL);
  g_iat_glUniform1fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + 0x4c05c0UL);
  g_iat_glUseProgram       = (gl_use_program_fn *)(g_opt_exe_base + 0x4c0620UL);
#endif

  if (!*g_iat_glUniform1f || !*g_iat_glUniform2fv || !*g_iat_glUniform3fv ||
      !*g_iat_glUniform4fv || !*g_iat_glUniformMatrix2fv || !*g_iat_glUniformMatrix3fv ||
      !*g_iat_glUniformMatrix4fv || !*g_iat_glUniform1fv || !*g_iat_glUseProgram) {
    if (g_opt_log)
      g_opt_log("EngineOpt skip UniformCache: unresolved GLESv2 IAT slot");
    return 0;
  }

  memset(&g_uc_val_cache, 0, sizeof(g_uc_val_cache));
  memset(&g_uc_slot_cache, 0, sizeof(g_uc_slot_cache));
#if FL_GAME_BUILD == 765779
  g_orig_apply_uniform_list = (apply_uniform_list_fn)(g_opt_exe_base + 0x386f90UL);
#elif FL_GAME_BUILD == 768513
  g_orig_apply_uniform_list = (apply_uniform_list_fn)(g_opt_exe_base + 0x38aa80UL);
#else
  g_orig_apply_uniform_list = (apply_uniform_list_fn)(g_opt_exe_base + 0x38aa70UL);
#endif

#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x53f988UL, 0, 0x387610UL,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_patch_vtable_slot(0x5452e8UL, 0, 0x38b100UL,
#else
  if (!sj_srv_patch_vtable_slot(0x5452e8UL, 0, 0x38b0f0UL,
#endif
                                (uintptr_t)sj_apply_uniforms_hook, &o_apply,
                                "cShader::ApplyUniforms_vt1")) {
    return 0;
  }
  g_orig_apply_uniforms = (apply_uniforms_fn)o_apply;

  /* Both shader tables share the uniform cache. Require the complete pair. */
#if FL_GAME_BUILD == 765779
  if (!sj_srv_patch_vtable_slot(0x53f9f0UL, 0, 0x387610UL,
#elif FL_GAME_BUILD == 768513
  if (!sj_srv_patch_vtable_slot(0x545350UL, 0, 0x38b100UL,
#else
  if (!sj_srv_patch_vtable_slot(0x545350UL, 0, 0x38b0f0UL,
#endif
                                (uintptr_t)sj_apply_uniforms_hook, &o_apply2,
                                "cShader::ApplyUniforms_vt2"))
    return 0;

  /* Opt 8B: DrawAnimFrame prologue detour to trim fastanim_bones vec4 upload. */
  if (!r3_selected && !(fl_compat&FL_COMPAT_TWEEN) &&
#if FL_GAME_BUILD == 765779
      sj_srv_verify_bytes(0x0f30e0UL, sig_draw_anim, sizeof(sig_draw_anim), "DrawAnimFrame")) {
#elif FL_GAME_BUILD == 768513
      sj_srv_verify_bytes(0x0dcbf0UL, sig_draw_anim, sizeof(sig_draw_anim), "DrawAnimFrame")) {
#else
      sj_srv_verify_bytes(0xdcc00UL, sig_draw_anim, sizeof(sig_draw_anim), "DrawAnimFrame")) {
#endif
    g_fastanim_tls_idx = TlsAlloc();
    if (g_fastanim_tls_idx != TLS_OUT_OF_INDEXES) {
#if FL_GAME_BUILD == 765779
      if (sj_srv_install_detour(0x0f30e0UL, sig_draw_anim, sizeof(sig_draw_anim), 5,
#elif FL_GAME_BUILD == 768513
      if (sj_srv_install_detour(0x0dcbf0UL, sig_draw_anim, sizeof(sig_draw_anim), 5,
#else
      if (sj_srv_install_detour(0xdcc00UL, sig_draw_anim, sizeof(sig_draw_anim), 5,
#endif
                                (uintptr_t)sj_draw_anim_frame_hook, &o_draw,
                                "DrawAnimFrame")) {
        g_orig_draw_anim_frame = (draw_anim_frame_fn)o_draw;
        *out_bones_trim = 1;
      } else {
        TlsFree(g_fastanim_tls_idx);
        g_fastanim_tls_idx = TLS_OUT_OF_INDEXES;
      }
    }
  }

  return 1;
}

/* =========================================================================
** Public Entrypoints (Client-Only Hooks: Opt 3, Opt 7, Opt 8)
** ========================================================================= */

static void sj_dst_opt_win64_on_lua_close(lua_State *L)
{
  if (!g_opt_exe_base)
    return;
  if (L == NULL || g_pace_sim_L == L) {
    __atomic_add_fetch(&fl_render_epoch,1u,__ATOMIC_RELEASE);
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
