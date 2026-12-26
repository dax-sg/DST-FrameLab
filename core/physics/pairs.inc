/* Derived from f1sherb0y/StarveJIT, v1.1.3, commit 6adf215, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#include "slab.h"
/* Legacy single-TU fixtures only. The production link uses fl_core. */
#ifndef FL_V8_LINK
#include "adjacency.c"
#endif
#ifndef FL_V8_LINK
#include "slab.c"
#endif
/* Bullet hooks */
static inline int32_t sj_srv_bt_proxy_uid(const void *proxy)
{
  return *(const int32_t *)((const uint8_t *)proxy + 0x18);
}

typedef void        *(*srv_bt_dtor_fn)(void *self, uint32_t flags);
typedef SjSrvBtPair *(*srv_bt_add_fn)(void *self, void *p0, void *p1);
typedef void        *(*srv_bt_rm_fn)(void *self, void *p0, void *p1, void *disp);
typedef void         (*srv_bt_rm_contain_fn)(void *self, void *proxy, void *disp);
typedef void         (*srv_bt_clean_proxy_fn)(void *self, void *proxy, void *disp);
typedef SjSrvBtPair *(*srv_bt_find_pair_fn)(void *self, void *p0, void *p1);
typedef void         (*srv_bt_clean_pair_fn)(void *self, SjSrvBtPair *pair, void *disp);

static srv_bt_dtor_fn        g_srv_orig_bt_dtor = NULL;
static srv_bt_add_fn         g_srv_orig_bt_add = NULL;
static srv_bt_rm_fn          g_srv_orig_bt_rm = NULL;
static srv_bt_rm_contain_fn  g_srv_orig_bt_rm_contain = NULL;
static srv_bt_clean_proxy_fn g_srv_orig_bt_clean_proxy = NULL;
static srv_bt_find_pair_fn   g_srv_bt_find_pair = NULL;
static srv_bt_clean_pair_fn  g_srv_bt_clean_pair = NULL;
static int32_t              *g_srv_bt_overlapping_pairs = NULL;

#define SJ_SRV_BT_MAX_CACHES 16
typedef struct SjSrvBtSidecar {
  void      *cache_ptr;
  SjSrvBtAdj adj;
} SjSrvBtSidecar;

static SjSrvBtSidecar g_srv_bt_caches[SJ_SRV_BT_MAX_CACHES];

static SjSrvBtAdj *sj_srv_bt_get_sidecar(void *cache_ptr, int create)
{
  int i, free_idx = -1;
  for (i = 0; i < SJ_SRV_BT_MAX_CACHES; i++) {
    if (g_srv_bt_caches[i].cache_ptr == cache_ptr)
      return &g_srv_bt_caches[i].adj;
    if (free_idx < 0 && g_srv_bt_caches[i].cache_ptr == NULL)
      free_idx = i;
  }
  if (!create || free_idx < 0)
    return NULL;
  g_srv_bt_caches[free_idx].cache_ptr = cache_ptr;
  sj_srv_adj_init(&g_srv_bt_caches[free_idx].adj);
  return &g_srv_bt_caches[free_idx].adj;
}

static void sj_srv_bt_free_sidecar(void *cache_ptr)
{
  int i;
  for (i = 0; i < SJ_SRV_BT_MAX_CACHES; i++) {
    if (g_srv_bt_caches[i].cache_ptr == cache_ptr) {
      sj_srv_adj_free(&g_srv_bt_caches[i].adj);
      g_srv_bt_caches[i].cache_ptr = NULL;
      return;
    }
  }
}

static int sj_srv_bt_rebuild_sidecar(SjSrvBtAdj *adj, const SjSrvBtHashedCache *cache)
{
  int32_t i;
  sj_srv_adj_clear(adj);
  if (cache->m_capacity > 0 && !sj_srv_adj_ensure_links(adj, cache->m_capacity)) {
    adj->valid = 0;
    return 0;
  }
  for (i = 0; i < cache->m_size; i++) {
    const SjSrvBtPair *p = &cache->m_data[i];
    if (!p->p0 || !p->p1 ||
        !sj_srv_adj_insert_pair(adj, i, sj_srv_bt_proxy_uid(p->p0), sj_srv_bt_proxy_uid(p->p1))) {
      adj->valid = 0;
      return 0;
    }
  }
  adj->tracked_size = cache->m_size;
  adj->valid = 1;
  return 1;
}

static void *sj_srv_bt_dtor_hook(void *self, uint32_t flags)
{
  sj_srv_bt_free_sidecar(self);
  return g_srv_orig_bt_dtor(self, flags);
}

#if FL_ROLE_CLIENT
static SjSrvBtPair *sj_srv_bt_add_hook(void *self, void *p0, void *p1)
{
  SjSrvBtHashedCache *cache = (SjSrvBtHashedCache *)self;
  SjSrvBtAdj *adj = sj_srv_bt_get_sidecar(self, 1);
  int32_t old_size;
  SjSrvBtPair *ret;

  if (adj && (!adj->valid || adj->tracked_size != cache->m_size))
    sj_srv_bt_rebuild_sidecar(adj, cache);

  old_size = cache->m_size;
  ret = g_srv_orig_bt_add(self, p0, p1);

  if (adj && adj->valid) {
    if (ret && cache->m_size == old_size + 1) {
      if ((cache->m_capacity > adj->links_cap && !sj_srv_adj_ensure_links(adj, cache->m_capacity)) ||
          !sj_srv_adj_insert_pair(adj, old_size,
                                  sj_srv_bt_proxy_uid(ret->p0), sj_srv_bt_proxy_uid(ret->p1))) {
        adj->valid = 0;
      }
    } else if (cache->m_size != old_size) {
      sj_srv_bt_rebuild_sidecar(adj, cache);
    }
  }
#else
/* A stable broadphase resubmits many existing pairs. Keep the unchanged
 * case small. The callback still runs for every candidate in Bullet order.
 * Re-entering the cache can invalidate the sidecar during the callback. */
static __attribute__((noinline)) void fl_track_pair_growth(SjSrvBtAdj *adj,
    SjSrvBtHashedCache *cache,int32_t old_size,SjSrvBtPair *ret)
{
  /* A nested add can process the append before this call returns.
   * Only link one proven fresh tail. Reconcile any other change in full. */
  if (adj->tracked_size==old_size && ret && cache->m_size==old_size+1 &&
      ret==&cache->m_data[old_size] && ret->p0 && ret->p1) {
    if ((cache->m_capacity>adj->links_cap && !sj_srv_adj_ensure_links(adj,cache->m_capacity)) ||
        !sj_srv_adj_insert_pair(adj,old_size,sj_srv_bt_proxy_uid(ret->p0),sj_srv_bt_proxy_uid(ret->p1)))
      adj->valid=0;
  } else {
    sj_srv_bt_rebuild_sidecar(adj,cache);
  }
}

static SjSrvBtPair *sj_srv_bt_add_hook(void *self, void *p0, void *p1)
{
  SjSrvBtHashedCache *cache=(SjSrvBtHashedCache *)self;
  SjSrvBtAdj *adj=g_srv_bt_caches[0].cache_ptr==self ? &g_srv_bt_caches[0].adj :
                                                    sj_srv_bt_get_sidecar(self,1);
  if (adj && (!adj->valid || adj->tracked_size!=cache->m_size))
    sj_srv_bt_rebuild_sidecar(adj,cache);
  int32_t old_size=cache->m_size;
  SjSrvBtPair *ret=g_srv_orig_bt_add(self,p0,p1);
  if (adj && adj->valid && cache->m_size!=old_size)
    fl_track_pair_growth(adj,cache,old_size,ret);
#endif /* FL_ROLE_CLIENT */
  return ret;
}

static void *sj_srv_bt_rm_hook(void *self, void *p0, void *p1, void *disp)
{
  SjSrvBtHashedCache *cache = (SjSrvBtHashedCache *)self;
  SjSrvBtAdj *adj = sj_srv_bt_get_sidecar(self, 0);
  SjSrvBtPair *found;
  int32_t size, idx, last;
  int32_t rem_u0, rem_u1, last_u0, last_u1;
  void *ret;

  if (!adj || !adj->valid)
    return g_srv_orig_bt_rm(self, p0, p1, disp);
  if (adj->tracked_size != cache->m_size) {
    if (!sj_srv_bt_rebuild_sidecar(adj, cache))
      return g_srv_orig_bt_rm(self, p0, p1, disp);
  }

  found = g_srv_bt_find_pair(self, p0, p1);
  if (!found)
    return g_srv_orig_bt_rm(self, p0, p1, disp);

  size = cache->m_size;
  idx = (int32_t)(found - cache->m_data);
  last = size - 1;
  if (idx < 0 || idx >= size) {
    adj->valid = 0;
    return g_srv_orig_bt_rm(self, p0, p1, disp);
  }

  rem_u0  = sj_srv_bt_proxy_uid(cache->m_data[idx].p0);
  rem_u1  = sj_srv_bt_proxy_uid(cache->m_data[idx].p1);
  last_u0 = sj_srv_bt_proxy_uid(cache->m_data[last].p0);
  last_u1 = sj_srv_bt_proxy_uid(cache->m_data[last].p1);

  ret = g_srv_orig_bt_rm(self, p0, p1, disp);

  if (cache->m_size == last) {
    sj_srv_adj_remove_swap(adj, idx, last, rem_u0, rem_u1, last_u0, last_u1);
  } else if (cache->m_size != size) {
    sj_srv_bt_rebuild_sidecar(adj, cache);
  }
  return ret;
}

static void sj_srv_bt_clean_proxy_hook(void *self, void *proxy, void *disp)
{
  SjSrvBtHashedCache *cache = (SjSrvBtHashedCache *)self;
  SjSrvBtAdj *adj;
  int32_t uid, node;

  if (!proxy || cache->m_size <= 0)
    return;
  adj = sj_srv_bt_get_sidecar(self, 0);
  if (!adj || !adj->valid) {
    g_srv_orig_bt_clean_proxy(self, proxy, disp);
    return;
  }
  if (adj->tracked_size != cache->m_size) {
    if (!sj_srv_bt_rebuild_sidecar(adj, cache)) {
      g_srv_orig_bt_clean_proxy(self, proxy, disp);
      return;
    }
  }

  uid = sj_srv_bt_proxy_uid(proxy);
  node = sj_srv_adj_head(adj, uid);
  while (node != -1) {
    int32_t next = adj->links[node].next;
    int32_t idx = node >> 1;
    if (idx < 0 || idx >= cache->m_size) {
      adj->valid = 0;
      g_srv_orig_bt_clean_proxy(self, proxy, disp);
      return;
    }
    SjSrvBtPair *pair = &cache->m_data[idx];
    if (pair->p0 == proxy || pair->p1 == proxy)
      g_srv_bt_clean_pair(self, pair, disp);
    node = next;
  }
}

static void sj_srv_bt_rm_contain_hook(void *self, void *proxy, void *disp)
{
  SjSrvBtHashedCache *cache = (SjSrvBtHashedCache *)self;
  SjSrvBtAdj *adj;
  int32_t uid;

  if (!proxy || cache->m_size <= 0)
    return;
  adj = sj_srv_bt_get_sidecar(self, 0);
  if (!adj || !adj->valid) {
    g_srv_orig_bt_rm_contain(self, proxy, disp);
    return;
  }
  if (adj->tracked_size != cache->m_size) {
    if (!sj_srv_bt_rebuild_sidecar(adj, cache)) {
      g_srv_orig_bt_rm_contain(self, proxy, disp);
      return;
    }
  }

  uid = sj_srv_bt_proxy_uid(proxy);
  for (;;) {
    int32_t node = sj_srv_adj_head(adj, uid);
    int32_t idx, before;
    SjSrvBtPair *p;

    if (node == -1)
      break;
    idx = node >> 1;
    if (idx < 0 || idx >= cache->m_size) {
      adj->valid = 0;
      g_srv_orig_bt_rm_contain(self, proxy, disp);
      return;
    }
    p = &cache->m_data[idx];
    before = cache->m_size;
    sj_srv_bt_rm_hook(self, p->p0, p->p1, disp);
    if (cache->m_size < before) {
      (*g_srv_bt_overlapping_pairs)--;
    } else {
      adj->valid = 0;
      g_srv_orig_bt_rm_contain(self, proxy, disp);
      return;
    }
  }
}

static int sj_srv_install_opt1_bullet(int want_slab, int *out_adj, int *out_defer,
                                      int *out_phys, int *out_sub, int *out_slab)
{
  /* Byte 7 is the first byte of a RIP-rel disp32 (differs between server & client). */
  static const uint8_t sig_find_pair[7] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0xff, 0x05
  };
  static const uint8_t sig_clean_pair[8] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83
  };
  static const uint8_t sig_defer[7] = {
    0xc6, 0x83, 0x1d, 0x01, 0x00, 0x00, 0x00
  };
  static const uint8_t sig_phys_deser[16] = {
#if FL_ABI_ORIGINAL
    0x66, 0x39, 0x83, 0xac, 0x00, 0x00, 0x00, 0x74,
    0x0b, 0x66, 0x89, 0x83, 0xb0, 0x00, 0x00, 0x00
#else
    0x66, 0x39, 0x83, 0xec, 0x00, 0x00, 0x00, 0x74,
    0x0b, 0x66, 0x89, 0x83, 0xf0, 0x00, 0x00, 0x00
#endif
  };
  static const uint8_t byte_01[1] = {0x01};
#if FL_ABI_ORIGINAL
  static const uint8_t byte_b0[1] = {0xb0};
#else
  static const uint8_t collision_group_offset[1] = {FL_PH_GROUP};
#endif

  int adj_ok = 0, defer_ok = 0, phys_ok = 0, sub_ok = 0, slab_ok = 0;

  /* Layer A: btHashedOverlappingPairCache O(degree) adjacency index */
  if (fl_context.process.flags & 1 && sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 0, g_srv_rvas->bullet.cache_dtor, "btCache::dtor") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 1, g_srv_rvas->bullet.cache_add, "btCache::addPair") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 2, g_srv_rvas->bullet.cache_remove, "btCache::removePair") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 3, g_srv_rvas->bullet.cache_rm_contain, "btCache::rmContaining") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 7, g_srv_rvas->bullet.cache_clean_pair, "btCache::cleanPairVt") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 9, g_srv_rvas->bullet.cache_clean_proxy, "btCache::cleanProxy") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.cache_vtable, 12, g_srv_rvas->bullet.cache_find_pair, "btCache::findPairVt") &&
      sj_srv_verify_bytes(g_srv_rvas->bullet.cache_find_pair, sig_find_pair, sizeof(sig_find_pair), "btCache::findPair") &&
      sj_srv_verify_bytes(g_srv_rvas->bullet.cache_clean_pair, sig_clean_pair, sizeof(sig_clean_pair), "btCache::cleanPair")) {
    uintptr_t o0 = 0, o1 = 0, o2 = 0, o3 = 0, o9 = 0;
    g_srv_bt_find_pair         = (srv_bt_find_pair_fn)(g_srv_base + g_srv_rvas->bullet.cache_find_pair);
    g_srv_bt_clean_pair        = (srv_bt_clean_pair_fn)(g_srv_base + g_srv_rvas->bullet.cache_clean_pair);
    g_srv_bt_overlapping_pairs = (int32_t *)(g_srv_base + g_srv_rvas->bullet.g_overlapping);

    g_srv_orig_bt_dtor        = (srv_bt_dtor_fn)(g_srv_base + g_srv_rvas->bullet.cache_dtor);
    g_srv_orig_bt_add         = (srv_bt_add_fn)(g_srv_base + g_srv_rvas->bullet.cache_add);
    g_srv_orig_bt_rm          = (srv_bt_rm_fn)(g_srv_base + g_srv_rvas->bullet.cache_remove);
    g_srv_orig_bt_rm_contain  = (srv_bt_rm_contain_fn)(g_srv_base + g_srv_rvas->bullet.cache_rm_contain);
    g_srv_orig_bt_clean_proxy = (srv_bt_clean_proxy_fn)(g_srv_base + g_srv_rvas->bullet.cache_clean_proxy);

    if (sj_srv_patch_vtable_slot(g_srv_rvas->bullet.cache_vtable, 0, g_srv_rvas->bullet.cache_dtor, (uintptr_t)sj_srv_bt_dtor_hook, &o0, "btCache[0]") &&
        sj_srv_patch_vtable_slot(g_srv_rvas->bullet.cache_vtable, 1, g_srv_rvas->bullet.cache_add, (uintptr_t)sj_srv_bt_add_hook, &o1, "btCache[1]") &&
        sj_srv_patch_vtable_slot(g_srv_rvas->bullet.cache_vtable, 2, g_srv_rvas->bullet.cache_remove, (uintptr_t)sj_srv_bt_rm_hook, &o2, "btCache[2]") &&
        sj_srv_patch_vtable_slot(g_srv_rvas->bullet.cache_vtable, 3, g_srv_rvas->bullet.cache_rm_contain, (uintptr_t)sj_srv_bt_rm_contain_hook, &o3, "btCache[3]") &&
        sj_srv_patch_vtable_slot(g_srv_rvas->bullet.cache_vtable, 9, g_srv_rvas->bullet.cache_clean_proxy, (uintptr_t)sj_srv_bt_clean_proxy_hook, &o9, "btCache[9]")) {
      adj_ok = 1;
    }
  }

  /* Layer B: Enable btDbvtBroadphase::m_deferedcollide = 1 */
  if ((fl_context.process.flags&FL_DEFER) && sj_srv_verify_bytes(g_srv_rvas->bullet.dbvt_ctor_defer, sig_defer, sizeof(sig_defer), "btDbvt::ctor_defer") &&
      sj_srv_verify_bytes(g_srv_rvas->bullet.dbvt_reset_defer, sig_defer, sizeof(sig_defer), "btDbvt::reset_defer")) {
    int b1 = sj_srv_patch_bytes(g_srv_rvas->bullet.dbvt_ctor_defer, sig_defer, sizeof(sig_defer), 6, byte_01, 1, "btDbvt::ctor_defer");
    int b2 = sj_srv_patch_bytes(g_srv_rvas->bullet.dbvt_reset_defer, sig_defer, sizeof(sig_defer), 6, byte_01, 1, "btDbvt::reset_defer");
    defer_ok = (b1 && b2);
  }

  /* Layer C: Fix Klei PhysicsComponent::Deserialize 0xac -> 0xb0 typo */
  phys_ok = (fl_context.process.flags&FL_DESER) && sj_srv_patch_bytes(g_srv_rvas->bullet.phys_deser_typo, sig_phys_deser, sizeof(sig_phys_deser),
#if FL_ABI_ORIGINAL
                               3, byte_b0, 1, "PhysicsComponent::Deserialize");
#else
                               3, collision_group_offset, 1, "PhysicsComponent::Deserialize");
#endif

  sub_ok=1; /* installed separately */
  /* Layer E: Bullet 16B-aligned multi-class slab via .data pointer swap */
  if (want_slab) {
    uintptr_t *p_alloc = (uintptr_t *)(g_srv_base + g_srv_rvas->bullet.aligned_alloc_ptr);
    uintptr_t *p_free  = (uintptr_t *)(g_srv_base + g_srv_rvas->bullet.aligned_free_ptr);
    uintptr_t exp_alloc = g_srv_base + g_srv_rvas->bullet.aligned_alloc_def;
    uintptr_t exp_free  = g_srv_base + g_srv_rvas->bullet.aligned_free_def;
    if (*p_alloc == exp_alloc && *p_free == exp_free &&
        fl_slab_prepare((srv_bt_aligned_alloc_fn)exp_alloc,(srv_bt_aligned_free_fn)exp_free)) {
      uintptr_t a=(uintptr_t)sj_srv_bt_slab_alloc, f=(uintptr_t)sj_srv_bt_slab_free;
      slab_ok=fl_stage(p_alloc,&a,sizeof(a)) && fl_stage(p_free,&f,sizeof(f));
    }
  }

  *out_adj   = adj_ok;
  *out_defer = defer_ok;
  *out_phys  = phys_ok;
  *out_sub   = sub_ok;
  *out_slab  = slab_ok;
  return (adj_ok || defer_ok || phys_ok || sub_ok || slab_ok);
}
