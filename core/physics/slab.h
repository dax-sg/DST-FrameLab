/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SJ_BT_SLAB_NCLASSES    4U
#define SJ_BT_SLAB_CLASS_SHIFT 22U                         /* 4 MB per class */
#define SJ_BT_SLAB_CLASS_BYTES (1UL << SJ_BT_SLAB_CLASS_SHIFT)
#define SJ_BT_SLAB_ARENA_BYTES (SJ_BT_SLAB_NCLASSES * SJ_BT_SLAB_CLASS_BYTES)
#define SJ_BT_SLAB_COMMIT_STEP (64U * 1024U)               /* 64 KB commit */
typedef void *(*srv_bt_aligned_alloc_fn)(size_t size, int alignment);
typedef void  (*srv_bt_aligned_free_fn)(void *ptr);

/* Select backing allocator once, before hook publication. */
void fl_slab_publish(void);
void fl_slab_cancel(void);
int fl_slab_prepare(srv_bt_aligned_alloc_fn alloc, srv_bt_aligned_free_fn release);
typedef struct {size_t committed,live,peak,operations,contended;} FlSlabStats;
FlSlabStats fl_slab_stats(void);
int sj_srv_bt_slab_class(size_t size, int alignment);
void *sj_srv_bt_slab_alloc(size_t size, int alignment);
void sj_srv_bt_slab_free(void *ptr);
#ifdef __cplusplus
}
#endif
