/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "repeat.h"
#ifdef __cplusplus
extern "C" {
#endif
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
/* =========================================================================
** Opt 26 (Opt 74D-2): 64-Bit Tag Bloom Filter + 64-Slot 32B Packed Per-Cell
**                     SoA Snapshot Cache for FindEntities v5
** ========================================================================= */
#define SJ_SRV_FE_CELL_SNAP_SLOTS   64u
#define SJ_SRV_FE_CELL_SNAP_MASK    (SJ_SRV_FE_CELL_SNAP_SLOTS - 1u)
#define SJ_SRV_FE_CELL_SNAP_MAX_ENT 2048u

typedef struct SjSrvFePackedEnt {
  float          x, y, z;
  uint32_t       guid;
  uint64_t       bloom64;
  const uint8_t *ent;
} SjSrvFePackedEnt;

typedef struct SjSrvFeCellSnapSlot {
  const SjMsvcSpatialCell *cell;
  void *const             *cell_begin;
  void *const             *cell_end;
  uint64_t                 epoch;
  uint32_t                 pos_epoch;
  uint32_t                 count;
  uint32_t                 cap;
  uint8_t                  pair_mru;
  SjSrvFePackedEnt        *items;
} SjSrvFeCellSnapSlot;

#define FL_EMPTY_SLOTS 128u
#define FL_EMPTY_MAX 2048u
#define FL_REG_SLOTS 256u
typedef struct FlPresence {
    const SjMsvcSpatialCell *cell;
    uint64_t epoch, version;
    uint32_t count,groups_ready;
    uint64_t tags[64];
} FlPresence;
typedef struct FlRegKey {
    const void *g;
    const void *sim;
    uint32_t tag;
    int state;
} FlRegKey;

#define FL_TAG_STRIDE 128u
typedef struct FlOrderChoice {uint32_t key;uint8_t repeats,uses;uint16_t reserve;} FlOrderChoice;
typedef uint64_t FlTagGroups[FL_EMPTY_MAX/64][FL_TAG_STRIDE];
/* One active executable per DLL. Both JIT layouts use the same owner.
   Never inspect an old member pointer. Only compare to the live vector. */
typedef struct {
    const void *owner;
    uint64_t generation,epoch,added,add_clock,rollovers;
    uint32_t pos_epoch[256];
    float last_size;
    uint32_t filled_pairs; /* bit n covers slots 2n and 2n+1, in Win64 padding */
    size_t bytes,peak;
    uint64_t since_ms,released;
    SjSrvFeCellSnapSlot snaps[SJ_SRV_FE_CELL_SNAP_SLOTS];
    FlRegKey registry[FL_REG_SLOTS];
    FlOrderChoice choices[512];
    FlRepeat repeat;
    uint64_t versions[4096];
    FlPresence presence[FL_EMPTY_SLOTS];
    const void *members[FL_EMPTY_SLOTS][FL_EMPTY_MAX];
    const void *snap_members[SJ_SRV_FE_CELL_SNAP_SLOTS][SJ_SRV_FE_CELL_SNAP_MAX_ENT];
} FlSpatialCache;
extern FlSpatialCache fl_space;
extern FlTagGroups fl_server_groups[FL_EMPTY_SLOTS];
int fl_space_open(FlSpatialCache *cache,const void *owner);
int fl_space_transfer(FlSpatialCache *cache,const void *owner);
int fl_space_close(FlSpatialCache *cache,const void *owner);
void fl_space_reserve(FlSpatialCache *cache,SjSrvFeCellSnapSlot *slot,uint32_t count);
static inline unsigned fl_presence_slot(uint32_t tag) {return (tag*2654435761u)>>20;}
#ifdef __cplusplus
}
#endif
