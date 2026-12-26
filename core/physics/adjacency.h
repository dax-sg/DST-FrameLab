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
  /* A lossy index hint, never an unverified UID -> pair mapping. */
  uint32_t recent[256];
} SjSrvBtAdj;
int sj_srv_adj_ensure_links(SjSrvBtAdj *adj,int32_t min_pair_cap);
void sj_srv_adj_init(SjSrvBtAdj *adj);
void sj_srv_adj_free(SjSrvBtAdj *adj);
void sj_srv_adj_clear(SjSrvBtAdj *adj);
int32_t sj_srv_adj_head(const SjSrvBtAdj *adj, int32_t uid);
int sj_srv_adj_insert_pair(SjSrvBtAdj *adj, int32_t pair_idx,
                                      int32_t uid0, int32_t uid1);
void sj_srv_adj_remove_swap(SjSrvBtAdj *adj, int32_t idx, int32_t last,
                                       int32_t rem_u0, int32_t rem_u1,
                                       int32_t last_u0, int32_t last_u1);
#ifdef __cplusplus
}
#endif
