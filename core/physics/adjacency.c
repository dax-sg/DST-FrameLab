/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#include "adjacency.h"
#include <stdlib.h>
#include <string.h>
/* =========================================================================
** Opt 1A: Bullet Per-Proxy O(degree) Adjacency Index
** ========================================================================= */

static inline uint32_t sj_srv_uid_hash(int32_t uid)
{
  uint32_t x = (uint32_t)uid;
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

void sj_srv_adj_init(SjSrvBtAdj *adj)
{
  memset(adj, 0, sizeof(*adj));
  adj->valid = 1;
}

void sj_srv_adj_free(SjSrvBtAdj *adj)
{
  free(adj->links);
  free(adj->map);
  memset(adj, 0, sizeof(*adj));
}

void sj_srv_adj_clear(SjSrvBtAdj *adj)
{
  if (adj->map && adj->map_cap > 0)
    memset(adj->map, 0, (size_t)adj->map_cap * sizeof(SjSrvUidSlot));
  adj->map_count = 0;
  adj->tracked_size = 0;
  adj->valid = 1;
}

int sj_srv_adj_ensure_links(SjSrvBtAdj *adj, int32_t min_pair_cap)
{
  int32_t new_cap;
  SjSrvAdjLink *new_links;

  if (min_pair_cap <= adj->links_cap)
    return 1;
  new_cap = adj->links_cap ? adj->links_cap : 256;
  while (new_cap < min_pair_cap) {
    if (new_cap > (INT32_MAX / 4))
      return 0;
    new_cap *= 2;
  }
  new_links = (SjSrvAdjLink *)realloc(adj->links, (size_t)new_cap * 2 * sizeof(SjSrvAdjLink));
  if (!new_links)
    return 0;
  adj->links = new_links;
  adj->links_cap = new_cap;
  return 1;
}

static int sj_srv_adj_grow_map(SjSrvBtAdj *adj, uint32_t min_cap)
{
  uint32_t new_cap = adj->map_cap ? (adj->map_cap * 2) : 256U;
  uint32_t new_mask, i;
  SjSrvUidSlot *new_map;

  while (new_cap < min_cap) {
    if (new_cap > 0x40000000U)
      return 0;
    new_cap *= 2;
  }
  new_map = (SjSrvUidSlot *)calloc(new_cap, sizeof(SjSrvUidSlot));
  if (!new_map)
    return 0;
  new_mask = new_cap - 1;
  if (adj->map) {
    for (i = 0; i < adj->map_cap; i++) {
      if (adj->map[i].used) {
        uint32_t pos = sj_srv_uid_hash(adj->map[i].uid) & new_mask;
        while (new_map[pos].used)
          pos = (pos + 1) & new_mask;
        new_map[pos] = adj->map[i];
      }
    }
    free(adj->map);
  }
  adj->map = new_map;
  adj->map_cap = new_cap;
  adj->map_mask = new_mask;
  return 1;
}

static SjSrvUidSlot *sj_srv_adj_map_find(const SjSrvBtAdj *adj, int32_t uid, uint32_t *out_pos)
{
  uint32_t mask, pos;

  if (!adj->map || adj->map_cap == 0)
    return NULL;
  mask = adj->map_mask;
  pos = sj_srv_uid_hash(uid) & mask;
  while (adj->map[pos].used) {
    if (adj->map[pos].uid == uid) {
      if (out_pos) *out_pos = pos;
      return &adj->map[pos];
    }
    pos = (pos + 1) & mask;
  }
  return NULL;
}

static SjSrvUidSlot *sj_srv_adj_map_get_or_insert(SjSrvBtAdj *adj, int32_t uid)
{
  uint32_t mask, pos;

  /* Consecutive appends commonly revisit a proxy. Recheck both occupied
     and UID after an erase, a shift or a rebuild. Map capacity never shrinks
     before free(). The masked hint is also safe on an empty/reused map. */
  unsigned bucket=(uint32_t)uid&255u;
  if(adj->map){
    SjSrvUidSlot *hit=adj->map+(adj->recent[bucket] & adj->map_mask);
    if(hit->used && hit->uid==uid)return hit;
  }
  if (!adj->map || (uint64_t)(adj->map_count + 1) * 4ULL >= (uint64_t)adj->map_cap * 3ULL) {
    if (!sj_srv_adj_grow_map(adj, adj->map_cap ? adj->map_cap * 2 : 256U))
      return NULL;
  }
  mask = adj->map_mask;
  pos = sj_srv_uid_hash(uid) & mask;
  while (adj->map[pos].used) {
    if (adj->map[pos].uid == uid) {
      adj->recent[bucket]=pos;
      return &adj->map[pos];
    }
    pos = (pos + 1) & mask;
  }
  adj->recent[bucket]=pos;
  adj->map[pos].uid = uid;
  adj->map[pos].head = -1;
  adj->map[pos].used = 1;
  adj->map_count++;
  return &adj->map[pos];
}

static void sj_srv_adj_map_erase_pos(SjSrvBtAdj *adj, uint32_t pos)
{
  uint32_t mask = adj->map_mask;
  uint32_t hole = pos;
  uint32_t cur = (hole + 1) & mask;

  while (adj->map[cur].used) {
    uint32_t home = sj_srv_uid_hash(adj->map[cur].uid) & mask;
    if (((cur - home) & mask) >= ((cur - hole) & mask)) {
      adj->map[hole] = adj->map[cur];
      hole = cur;
    }
    cur = (cur + 1) & mask;
  }
  adj->map[hole].used = 0;
  adj->map[hole].head = -1;
  adj->map_count--;
}

int32_t sj_srv_adj_head(const SjSrvBtAdj *adj, int32_t uid)
{
  SjSrvUidSlot *slot = sj_srv_adj_map_find(adj, uid, NULL);
  return slot ? slot->head : -1;
}

static int sj_srv_adj_link_insert(SjSrvBtAdj *adj, int32_t uid, int32_t node)
{
  SjSrvUidSlot *slot = sj_srv_adj_map_get_or_insert(adj, uid);
  int32_t old_head;

  if (!slot)
    return 0;
  old_head = slot->head;
  adj->links[node].prev = -1;
  adj->links[node].next = old_head;
  if (old_head != -1)
    adj->links[old_head].prev = node;
  slot->head = node;
  return 1;
}

static void sj_srv_adj_link_unlink(SjSrvBtAdj *adj, int32_t uid, int32_t node)
{
  int32_t p = adj->links[node].prev;
  int32_t n = adj->links[node].next;

  if (p != -1) {
    adj->links[p].next = n;
  } else {
    uint32_t pos = 0;
    SjSrvUidSlot *slot = sj_srv_adj_map_find(adj, uid, &pos);
    if (slot) {
      if (n == -1)
        sj_srv_adj_map_erase_pos(adj, pos);
      else
        slot->head = n;
    }
  }
  if (n != -1)
    adj->links[n].prev = p;
  adj->links[node].prev = -1;
  adj->links[node].next = -1;
}

static void sj_srv_adj_link_relocate(SjSrvBtAdj *adj, int32_t uid,
                                     int32_t old_node, int32_t new_node)
{
  int32_t p = adj->links[old_node].prev;
  int32_t n = adj->links[old_node].next;

  adj->links[new_node].prev = p;
  adj->links[new_node].next = n;
  if (p != -1) {
    adj->links[p].next = new_node;
  } else {
    SjSrvUidSlot *slot = sj_srv_adj_map_find(adj, uid, NULL);
    if (slot)
      slot->head = new_node;
  }
  if (n != -1)
    adj->links[n].prev = new_node;
  adj->links[old_node].prev = -1;
  adj->links[old_node].next = -1;
}

int sj_srv_adj_insert_pair(SjSrvBtAdj *adj, int32_t pair_idx,
                                      int32_t uid0, int32_t uid1)
{
  if (pair_idx < 0 || pair_idx >= INT32_MAX/2) return 0;
  int32_t node0 = (pair_idx << 1) | 0;
  int32_t node1 = (pair_idx << 1) | 1;

  if (!sj_srv_adj_ensure_links(adj, pair_idx + 1))
    return 0;
  if (!sj_srv_adj_link_insert(adj, uid0, node0))
    return 0;
  if (!sj_srv_adj_link_insert(adj, uid1, node1)) {
    sj_srv_adj_link_unlink(adj, uid0, node0);
    return 0;
  }
  adj->tracked_size = pair_idx + 1;
  return 1;
}

void sj_srv_adj_remove_swap(SjSrvBtAdj *adj, int32_t idx, int32_t last,
                                       int32_t rem_u0, int32_t rem_u1,
                                       int32_t last_u0, int32_t last_u1)
{
  sj_srv_adj_link_unlink(adj, rem_u0, (idx << 1) | 0);
  sj_srv_adj_link_unlink(adj, rem_u1, (idx << 1) | 1);
  if (idx != last) {
    sj_srv_adj_link_relocate(adj, last_u0, (last << 1) | 0, (idx << 1) | 0);
    sj_srv_adj_link_relocate(adj, last_u1, (last << 1) | 1, (idx << 1) | 1);
  }
  adj->tracked_size = last;
}

