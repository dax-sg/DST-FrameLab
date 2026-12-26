/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#include "slab.h"
#include <windows.h>
#include <malloc.h>
/* =========================================================================
** Opt 1E: Bullet 16B-Aligned Multi-Class Slab Allocator (.data ptr swap)
**
** Reserves a single 16 MB contiguous virtual address range (4 classes x 4 MB:
** 64B, 128B, 256B, 512B), committing lazily in 64 KB chunks.
** Because all slab addresses lie strictly inside [arena, arena + 16MB),
** sj_srv_bt_slab_free() identifies foreign pointers in 2 instructions without
** ever dereferencing a header before the pointer!
** ========================================================================= */

static const size_t g_bt_slab_slot_sz[SJ_BT_SLAB_NCLASSES] = {
  64U, 128U, 256U, 512U
};

static srv_bt_aligned_alloc_fn g_srv_orig_bt_aligned_alloc = NULL;
static srv_bt_aligned_free_fn  g_srv_orig_bt_aligned_free = NULL;

static uint8_t  *g_bt_slab_arena = NULL;
static SRWLOCK g_bt_slab_init = SRWLOCK_INIT;
typedef struct __attribute__((aligned(64))) {
  SRWLOCK lock;
  void *head;
  size_t committed;
  size_t bump,live,peak,operations,contended;
} fl_bt_class_state;
/* SRWLOCK_INIT is zero. Keep a class's metadata on its own cache line. */
static fl_bt_class_state g_bt_class[SJ_BT_SLAB_NCLASSES];

int sj_srv_bt_slab_class(size_t size, int alignment)
{
  /* Only handle alignments <= 64 (power of two; all slots are >= 64B aligned). */
  if (size == 0 || size > 512U)
    return -1;
  if (alignment <= 0 || alignment > 64 || (alignment & (alignment - 1)) != 0)
    return -1;
  if (size <= 64U)  return 0;
  if (size <= 128U) return 1;
  if (size <= 256U) return 2;
  return 3;
}

/* The arena is process-owned, including after a Lua VM closes. Publication
 * is one-way: outstanding Bullet allocations must be recognizable at free. */
static uint8_t *sj_srv_bt_slab_ensure_arena(void)
{
  uint8_t *arena = __atomic_load_n(&g_bt_slab_arena, __ATOMIC_ACQUIRE);
  if (!arena) {
    AcquireSRWLockExclusive(&g_bt_slab_init);
    arena = __atomic_load_n(&g_bt_slab_arena, __ATOMIC_RELAXED);
    if (!arena) {
      arena = (uint8_t *)VirtualAlloc(NULL, SJ_BT_SLAB_ARENA_BYTES,
                                    MEM_RESERVE, PAGE_NOACCESS);
      if (arena) __atomic_store_n(&g_bt_slab_arena, arena, __ATOMIC_RELEASE);
    }
    ReleaseSRWLockExclusive(&g_bt_slab_init);
  }
  return arena;
}


/* Initialization runs on the single bootstrap thread. A discarded
   plan cannot pin the backing allocator of an uncommitted image.
   A published allocator survives world changes and is never rebound. */
static int fl_slab_bound;
void fl_slab_publish(void) {
    if(g_srv_orig_bt_aligned_alloc)fl_slab_bound=1;
}
void fl_slab_cancel(void) {
    if(fl_slab_bound)return;
    g_srv_orig_bt_aligned_alloc=NULL;
    g_srv_orig_bt_aligned_free=NULL;
}
int fl_slab_prepare(srv_bt_aligned_alloc_fn alloc,srv_bt_aligned_free_fn release) {
    if(!alloc || !release || !sj_srv_bt_slab_ensure_arena())return 0;
    if(g_srv_orig_bt_aligned_alloc)
        return alloc==g_srv_orig_bt_aligned_alloc && release==g_srv_orig_bt_aligned_free;
    g_srv_orig_bt_aligned_alloc=alloc;
    g_srv_orig_bt_aligned_free=release;
    return 1;
}
static inline void fl_slab_enter(fl_bt_class_state *pool) {
    if (!TryAcquireSRWLockExclusive(&pool->lock)) {
        AcquireSRWLockExclusive(&pool->lock);
        ++pool->contended;
    }
    ++pool->operations;
}
/* On-demand only. Never hold two locks. Each peak is local to one class. */
FlSlabStats fl_slab_stats(void) {
    FlSlabStats s={0};
    for(unsigned i=0;i<SJ_BT_SLAB_NCLASSES;++i){
        fl_bt_class_state *p=g_bt_class+i;
        AcquireSRWLockShared(&p->lock);
        s.committed+=p->committed;
        s.live+=p->live;
        s.peak+=p->peak;
        s.operations+=p->operations;
        s.contended+=p->contended;
        ReleaseSRWLockShared(&p->lock);
    }
    return s;
}
void *sj_srv_bt_slab_alloc(size_t size, int alignment)
{
  int cls = sj_srv_bt_slab_class(size, alignment);
  void *ret = NULL;

  if (cls >= 0) {
    uint8_t *arena = sj_srv_bt_slab_ensure_arena();
    if (arena) {
      fl_bt_class_state *pool = &g_bt_class[cls];
      fl_slab_enter(pool);
      if (pool->head) {
        ret = pool->head;
        pool->head = *(void **)ret;
      } else {
        size_t slot_sz = g_bt_slab_slot_sz[cls];
        size_t next_bump = pool->bump + slot_sz;
        if (next_bump <= SJ_BT_SLAB_CLASS_BYTES) {
          uint8_t *cls_base = arena + ((size_t)cls << SJ_BT_SLAB_CLASS_SHIFT);
          if (next_bump > pool->committed) {
            size_t new_comm = pool->committed + SJ_BT_SLAB_COMMIT_STEP;
            if (new_comm > SJ_BT_SLAB_CLASS_BYTES)
              new_comm = SJ_BT_SLAB_CLASS_BYTES;
            if (VirtualAlloc(cls_base + pool->committed,
                             new_comm - pool->committed,
                             MEM_COMMIT, PAGE_READWRITE)) {
              pool->committed = new_comm;
            }
          }
          if (next_bump <= pool->committed) {
            ret = cls_base + pool->bump;
            pool->bump = next_bump;
          }
        }
      }
      if(ret){
        pool->live+=g_bt_slab_slot_sz[cls];
        if(pool->peak<pool->live)pool->peak=pool->live;
      }
      ReleaseSRWLockExclusive(&pool->lock);
    }
    if (ret)
      return ret;
  }

  if (g_srv_orig_bt_aligned_alloc)
    return g_srv_orig_bt_aligned_alloc(size, alignment);
  return _aligned_malloc(size, (size_t)(alignment > 0 ? alignment : 16));
}

void sj_srv_bt_slab_free(void *ptr)
{
  if (!ptr)
    return;
  uint8_t *arena = __atomic_load_n(&g_bt_slab_arena, __ATOMIC_ACQUIRE);
  if (arena) {
    uintptr_t off = (uintptr_t)ptr - (uintptr_t)arena;
    if (off < SJ_BT_SLAB_ARENA_BYTES) {
      uint32_t cls = (uint32_t)(off >> SJ_BT_SLAB_CLASS_SHIFT);
      fl_bt_class_state *pool = &g_bt_class[cls];
      fl_slab_enter(pool);
      *(void **)ptr = pool->head;
      pool->head = ptr;
      pool->live-=g_bt_slab_slot_sz[cls];
      ReleaseSRWLockExclusive(&pool->lock);
      return;
    }
  }
  if (g_srv_orig_bt_aligned_free)
    g_srv_orig_bt_aligned_free(ptr);
  else
    _aligned_free(ptr);
}

