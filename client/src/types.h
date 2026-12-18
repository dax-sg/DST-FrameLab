/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#ifndef STARVEJIT_WIN64_SRV_UNIT_TEST
typedef struct SjMsvcPtrVec {
  void  *alloc_proxy; /* +0x00 (Klei stateful allocator) */
  void **begin;       /* +0x08 */
  void **end;         /* +0x10 */
  void **cap;         /* +0x18 */
} SjMsvcPtrVec;

typedef struct SjMsvcSpatialCell {
  int32_t      cx;    /* +0x00 */
  int32_t      cz;    /* +0x04 */
  SjMsvcPtrVec ents;  /* +0x08..+0x27 */
} SjMsvcSpatialCell;

/* Win64 LLP64 zlib 1.2.3 z_stream (uLong = 4B -> 88 bytes = 0x58).
   Verified in inflateInit2_ @ 0x26f502: `cmp r9d, 0x58`. */
typedef struct SjZStreamWin64 {
  const uint8_t *next_in;   /* +0x00 */
  uint32_t       avail_in;  /* +0x08 */
  uint32_t       total_in;  /* +0x0c */
  uint8_t       *next_out;  /* +0x10 */
  uint32_t       avail_out; /* +0x18 */
  uint32_t       total_out; /* +0x1c */
  char          *msg;       /* +0x20 */
  void          *state;     /* +0x28 */
  void          *zalloc;    /* +0x30 */
  void          *zfree;     /* +0x38 */
  void          *opaque;    /* +0x40 */
  int32_t        data_type; /* +0x48 */
  uint32_t       adler;     /* +0x4c */
  uint32_t       reserved;  /* +0x50 */
  uint32_t       pad54;     /* +0x54 */
} SjZStreamWin64;

typedef struct SjSrvAdjLink {
  int32_t prev;
  int32_t next;
} SjSrvAdjLink;

typedef struct SjSrvUidSlot {
  int32_t uid;
  int32_t head;
  uint8_t used;
} SjSrvUidSlot;

typedef struct SjSrvBtAdj {
  SjSrvAdjLink *links;
  int32_t       links_cap;
  SjSrvUidSlot *map;
  uint32_t      map_cap;
  uint32_t      map_mask;
  uint32_t      map_count;
  int32_t       tracked_size;
  int           valid;
} SjSrvBtAdj;

/* Opt 17: Bullet Step Pipeline Fast structs */
#define SJ_SRV_BT_DAMP_CACHE_SIZE 8u

typedef struct SjSrvBtDampCacheSlot {
  uint32_t damp_bits;
  uint32_t dt_bits;
  float    factor;
  uint32_t valid;
} SjSrvBtDampCacheSlot;

typedef struct SjSrvBtDampCache {
  SjSrvBtDampCacheSlot slots[SJ_SRV_BT_DAMP_CACHE_SIZE];
} SjSrvBtDampCache;

typedef struct SjSrvBtUfElem {
  int32_t m_id;
  int32_t m_sz;
} SjSrvBtUfElem;

typedef struct SjWinZipEntry {
  uint32_t hash;
  uint32_t local_hdr_off;
  uint32_t comp_size;
  uint32_t uncomp_size;
  uint16_t method;
  uint16_t flags;
  uint16_t name_len;
  uint32_t name_off;
} SjWinZipEntry;

typedef struct SjWinZipIndex {
  const uint8_t *base;
  size_t         size;
  size_t         data_end;
  SjWinZipEntry *slots;
  uint32_t       cap;
  uint32_t       mask;
  uint32_t       count;
} SjWinZipIndex;

/* MSVC cAnimManager sorted vector entry layouts (verified @ 0x13f0a0, 0x13f260) */
typedef struct SjMsvcBuildEntry {
  uint32_t hash;      /* +0x00 */
  uint32_t pad04;     /* +0x04 */
  void    *debug_str; /* +0x08 */
  void    *build_ptr; /* +0x10 */
} SjMsvcBuildEntry;

typedef struct SjMsvcAnimEntry {
  uint32_t hash;                 /* +0x00 */
  uint32_t pad04;                /* +0x04 */
  void    *debug_str;            /* +0x08 */
  uint8_t  bank_anim_data[0x40]; /* +0x10..+0x4f */
} SjMsvcAnimEntry;

typedef struct SjMsvcBankEntry {
  uint32_t         hash;        /* +0x00 */
  uint32_t         pad04;       /* +0x04 */
  void            *debug_str;   /* +0x08 */
  void            *alloc_proxy; /* +0x10 */
  SjMsvcAnimEntry *anim_beg;    /* +0x18 */
  SjMsvcAnimEntry *anim_end;    /* +0x20 */
  SjMsvcAnimEntry *anim_cap;    /* +0x28 */
} SjMsvcBankEntry;

/* Opt 7 v2 & Opt 8 v5: SpatialHash 64-slot cell cache & FindEntities radix item */
#define SJ_SRV_SH_CELL_HT64_SIZE 64u

typedef struct SjSrvShCellHt64Slot {
  const void              *sh;
  const SjMsvcSpatialCell *beg;
  const SjMsvcSpatialCell *end;
  const SjMsvcSpatialCell *cell;
  int32_t                  cx;
  int32_t                  cz;
} SjSrvShCellHt64Slot;

typedef struct SjSrvShCellHt64 {
  SjSrvShCellHt64Slot slots[SJ_SRV_SH_CELL_HT64_SIZE];
} SjSrvShCellHt64;

typedef struct SjSrvFindEntItem {
  float    dist2;
  uint32_t guid;
} SjSrvFindEntItem;
#endif /* !STARVEJIT_WIN64_SRV_UNIT_TEST */

/* Klei HashedString (16 bytes on Win64 MSVC) */
typedef struct SjMsvcHashedString {
  uint32_t    hash;      /* +0x00 */
  uint32_t    pad04;     /* +0x04 */
  const char *debug_str; /* +0x08 */
} SjMsvcHashedString;

typedef struct SjSrvBtPair {
  void *p0;
  void *p1;
  void *algorithm;
  void *internal_info1;
} SjSrvBtPair;

typedef struct SjSrvBtHashedCache {
  void       **vtable;     /* +0x00 */
  int32_t      pad08;      /* +0x08 */
  int32_t      m_size;     /* +0x0c */
  int32_t      m_capacity; /* +0x10 */
  int32_t      pad14;      /* +0x14 */
  SjSrvBtPair *m_data;     /* +0x18 */
} SjSrvBtHashedCache;

/* MSVC Luna<T>::RegType (24 bytes; verified in Entity::Register @ 0x11a980) */
typedef int (*sj_luna_mfunc_fn)(void *obj, lua_State *L);
typedef struct SjLunaReg {
  const char       *name;  /* +0x00 */
  sj_luna_mfunc_fn  mfunc; /* +0x08 */
  lua_CFunction     sfunc; /* +0x10 */
} SjLunaReg;

/* MSVC cTagSet opaque storage (0x50 bytes; verified in SimProxy::FindEntities
   @ 0x1268dc..0x1268f6: stack offsets +0x90, +0xe0, +0x130). */
typedef struct SjMsvcTagSet {
  uint8_t  raw[0x30]; /* +0x00..+0x2f */
  uint32_t *data;     /* +0x30 */
  void     *alloc;    /* +0x38 */
  uint32_t  count;    /* +0x40 */
  uint32_t  cap;      /* +0x44 */
  uint64_t  pad48;    /* +0x48 */
} SjMsvcTagSet;

/* Compile-time ABI layout proofs */
_Static_assert(sizeof(SjMsvcPtrVec) == 32, "MSVC Klei std::vector must be 32B");
_Static_assert(sizeof(SjMsvcSpatialCell) == 40, "MSVC SpatialCell must be 40B");
_Static_assert(sizeof(SjZStreamWin64) == 0x58, "Win64 LLP64 z_stream must be 0x58B");
_Static_assert(offsetof(SjZStreamWin64, state) == 0x28, "z_stream::state must be +0x28");
_Static_assert(sizeof(SjSrvBtPair) == 32, "Bullet btBroadphasePair must be 32B");
_Static_assert(sizeof(SjLunaReg) == 24, "MSVC Luna::RegType must be 24B");
_Static_assert(sizeof(SjMsvcTagSet) == 0x50, "MSVC cTagSet must be 0x50B");
_Static_assert(sizeof(SjMsvcBuildEntry) == 0x18, "MSVC BuildEntry must be 24B");
_Static_assert(sizeof(SjMsvcAnimEntry) == 0x50, "MSVC AnimEntry must be 80B");
_Static_assert(sizeof(SjMsvcBankEntry) == 0x30, "MSVC BankEntry must be 48B");
_Static_assert(offsetof(SjMsvcBankEntry, anim_beg) == 0x18, "BankEntry::anim_beg +0x18");
_Static_assert(offsetof(SjMsvcBankEntry, anim_end) == 0x20, "BankEntry::anim_end +0x20");
_Static_assert(sizeof(SjMsvcHashedString) == 16, "MSVC HashedString must be 16B");

/* =========================================================================
** Dual-Profile RVA Table & Shared State / Safe Win64 Patching Infrastructure
** ========================================================================= */

/* 768513 cPhysicsComponent only. The owner stays at +0x18. New relation
 * storage precedes the waker. Neither Transform nor Bullet layout changes
 * follow this shift. Both gameplay and packet replay use this definition. */
enum FlPhysicsLayout {
    FL_PH_WAKER = 0x60,
    FL_PH_TRANSFORM = 0x68,
    FL_PH_RADIUS = 0x70,
    FL_PH_MASS = 0x74,
    FL_PH_HEIGHT = 0x78,
    FL_PH_WORLD = 0x80,
    FL_PH_MOTOR_X = 0x94,
    FL_PH_MOTOR_Y = 0x98,
    FL_PH_MOTOR_Z = 0x9c,
    FL_PH_BODY = 0xb8,
    FL_PH_SHAPE = 0xc8,
    FL_PH_CONSTRAINT = 0xd0,
    FL_PH_MOTION = 0xd8,
    FL_PH_ACTIVE = 0xe4,
    FL_PH_KEEP_ON_SLEEP = 0xe5,
    FL_PH_WAKE_COUNT = 0xe6,
    FL_PH_MASK = 0xec,
    FL_PH_COLLIDES = 0xee,
    FL_PH_GROUP = 0xf0,
    FL_PH_NET_FLAGS = 0xf2,
    FL_PH_NET_DIRTY = 0xf4,
};

#define SRV_TAG_HASH_PLATFORM_WALK    0x383225a1u

FL_GLOBAL const SjWin64EngineRvas *g_srv_rvas FL_INIT(&g_sj_win64_rvas_srv_768513);
FL_GLOBAL uintptr_t                g_srv_base FL_INIT(0);
FL_GLOBAL sj_dst_opt_srv_log_fn    g_srv_log FL_INIT(NULL);
static sj_dst_opt_sim_gc_cb_fn  g_srv_sim_gc_client_cb = NULL;
static int                      g_srv_client_vis_opt_enabled = 0;
static int                      g_srv_rm3_vismask_opt_enabled = 0;
static int                      g_srv_opt2_host_dirty = 0;
static int                      g_srv_opt6_getent_hooked = 0;
static int                      g_srv_opt31_deref_hooked = 0;

static inline int sj_srv_is_pure_client(void)
{
  const uint8_t *nm;
  if (!g_srv_rvas || !g_srv_rvas->is_client || !g_srv_base)
    return 0;
  nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  return (nm != NULL && nm[0x309] == 0u);
}

/* Matches cNetworkReplicaManager::RemoveReplicaFromAllMaps: three 64-slot
   OrderedList arrays at self+0x8a8, +0x12a8, +0x1ca8, stride 0x28, size +0x08. */
static inline int sj_srv_opt2_rm_has_any_entries(const void *self)
{
  const uint8_t *base;
  uint32_t i;
  if (!self)
    return 0;
  base = (const uint8_t *)self + 0x8a8;
  for (i = 0; i < 64u; i++, base += 0x28) {
    if (*(const uint32_t *)(base + 0x08) != 0u ||
        *(const uint32_t *)(base + 0xa00 + 0x08) != 0u ||
        *(const uint32_t *)(base + 0x1400 + 0x08) != 0u) {
      return 1;
    }
  }
  return 0;
}
