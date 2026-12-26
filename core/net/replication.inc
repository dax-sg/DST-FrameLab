#include "wire.inc"
/* Opt 14 v4: RM3 Full Pipeline pure kernels */
static int g_srv_rm3_full_enabled = 0;

/* Stock Win64 cEntity (without Linux Opt 10 MarkDirty hook) relies on
   ent[0x1c1] bit 1 (0x02) staying armed across ticks so cEntity::SerializeNetVars
   scans mNetVars (size at ent+0x1b8). An entity's header/NetVars section is
   guaranteed to emit 0 bits on incremental sync iff tags are clean, non-NetVar
   dirty bits (0xfc) are 0, and either bit 1 (0x02) is 0 or nv_count == 0. */
SJ_SRV_API int sj_srv_rm3_ent_header_is_clean(uint8_t tag_dirty,
                                              uint8_t ent_flags,
                                              uint64_t nv_count)
{
  if (tag_dirty != 0u) return 0;
  if ((ent_flags & 0xfcu) != 0u) return 0;
  if ((ent_flags & 0x02u) != 0u && nv_count != 0ULL) return 0;
  return 1;
}

/* Stock Win64 cEntity::PostSerialize (0x1025f0) reduces strictly to
   `ent[0x1c1] = 0x02u` (leaving ent[0x1c0] unchanged and skipping the mNetVars
   RB-tree walk) iff tags are clean, all non-bit-1 flags (0xfd, including bit 0)
   are 0, and either bit 1 (0x02) is 0 or nv_count == 0.
   CRITICAL: Any caller skipping stock cEntity::PostSerialize MUST still write
   `ent[0x1c1] = 0x02u` (matching 0x1027d6) so future NetVar updates replicate! */
SJ_SRV_API int sj_srv_rm3_ent_postser_rearm_only(uint8_t tag_dirty,
                                                 uint8_t ent_flags,
                                                 uint64_t nv_count)
{
  if (tag_dirty != 0u) return 0;
  if ((ent_flags & 0xfdu) != 0u) return 0;
  if ((ent_flags & 0x02u) != 0u && nv_count != 0ULL) return 0;
  return 1;
}

SJ_SRV_API int sj_srv_rm3_postser_can_skip_clean(uint32_t last_mode,
                                                 uint32_t bs_bits,
                                                 uint8_t tag_dirty,
                                                 uint8_t nv_ever_dirty)
{
  return (last_mode == 2u && bs_bits == 0u &&
          tag_dirty == 0u && nv_ever_dirty == 0u) ? 1 : 0;
}

static inline void sj_srv_bs_buf_write_bit(uint8_t *buf, uint32_t *bit_pos, int bit)
{
  uint32_t bp = *bit_pos;
  uint32_t byte_i = bp >> 3;
  uint32_t bit_mod = bp & 7u;
  if (bit_mod == 0u)
    buf[byte_i] = 0u;
  if (bit)
    buf[byte_i] |= (uint8_t)(0x80u >> bit_mod);
  *bit_pos = bp + 1u;
}

static inline void sj_srv_bs_buf_write_bits_u8_ra(uint8_t *buf, uint32_t *bit_pos,
                                                  uint8_t val, uint32_t nbits)
{
  uint32_t k;
  for (k = 0u; k < nbits; k++) {
    uint32_t shift = (nbits - 1u) - k;
    sj_srv_bs_buf_write_bit(buf, bit_pos, (int)((val >> shift) & 1u));
  }
}

static inline void sj_srv_bs_buf_write_u32_wire(uint8_t *buf, uint32_t *bit_pos,
                                                uint32_t val, int is_net_order)
{
  uint32_t w = is_net_order ? val : __builtin_bswap32(val);
  uint32_t bp = *bit_pos;
  uint32_t byte_i = bp >> 3;
  uint32_t bit_mod = bp & 7u;
  if (bit_mod == 0u) {
    memcpy(buf + byte_i, &w, 4u);
    *bit_pos = bp + 32u;
  } else {
    const uint8_t *sb = (const uint8_t *)&w;
    uint32_t rshift = bit_mod;
    uint32_t lshift = 8u - bit_mod;
    buf[byte_i + 0u] |= (uint8_t)(sb[0] >> rshift);
    buf[byte_i + 1u]  = (uint8_t)((sb[0] << lshift) | (sb[1] >> rshift));
    buf[byte_i + 2u]  = (uint8_t)((sb[1] << lshift) | (sb[2] >> rshift));
    buf[byte_i + 3u]  = (uint8_t)((sb[2] << lshift) | (sb[3] >> rshift));
    buf[byte_i + 4u]  = (uint8_t)(sb[3] << lshift);
    *bit_pos = bp + 32u;
  }
}

SJ_SRV_API int sj_srv_ent_serialize_tags_encode(const uint32_t *cur, uint32_t n_cur,
                                                const uint32_t *prev, uint32_t n_prev,
                                                int has_prev_vec, uint8_t dirty_flag,
                                                uint8_t ever_tags_bit, uint8_t full_sync,
                                                int is_net_order, uint8_t *out_buf,
                                                uint32_t out_cap_bits, uint32_t *io_bit_pos)
{
  uint32_t bp;
  if (!out_buf || !io_bit_pos)
    return -1;
  bp = *io_bit_pos;

  if ((ever_tags_bit == 0u || full_sync == 0u) && dirty_flag == 0u) {
    if (bp + 3u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    *io_bit_pos = bp;
    return 0;
  }
  if (n_cur > 63u || n_prev > 63u)
    return -1;

  if (!has_prev_vec || n_prev == 0u) {
    if (n_cur == 0u) {
      if (full_sync) {
        if (bp + 2u > out_cap_bits) return -1;
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
        *io_bit_pos = bp;
        return 1;
      } else {
        if (bp + 3u > out_cap_bits) return -1;
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
        *io_bit_pos = bp;
        return 0;
      }
    }
    {
      uint32_t i;
      if (bp + 8u + n_cur * 32u > out_cap_bits) return -1;
      sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
      sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
      sj_srv_bs_buf_write_bits_u8_ra(out_buf, &bp, (uint8_t)n_cur, 6u);
      for (i = 0u; i < n_cur; i++)
        sj_srv_bs_buf_write_u32_wire(out_buf, &bp, cur[i], is_net_order);
      *io_bit_pos = bp;
      return 1;
    }
  }

  if (n_cur == 0u) {
    if (bp + 2u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 0);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    *io_bit_pos = bp;
    return 1;
  }

  if (full_sync) {
    uint32_t i;
    if (bp + 8u + n_cur * 32u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bits_u8_ra(out_buf, &bp, (uint8_t)n_cur, 6u);
    for (i = 0u; i < n_cur; i++)
      sj_srv_bs_buf_write_u32_wire(out_buf, &bp, cur[i], is_net_order);
    *io_bit_pos = bp;
    return 1;
  }

  {
    uint32_t out_tags[64];
    uint32_t n_out = 0u, ic = 0u, ip = 0u, k;
    while (ic < n_cur) {
      if (ip < n_prev && cur[ic] >= prev[ip]) {
        if (cur[ic] == prev[ip]) ic++;
        ip++;
      } else {
        out_tags[n_out++] = cur[ic++];
      }
    }
    if (n_out < n_cur) {
      ic = 0u; ip = 0u;
      while (ic < n_cur && ip < n_prev) {
        if (cur[ic] < prev[ip]) ic++;
        else if (cur[ic] > prev[ip]) ip++;
        else { out_tags[n_out++] = cur[ic++]; ip++; }
      }
    }
    if (bp + 8u + n_out * 32u > out_cap_bits) return -1;
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bit(out_buf, &bp, 1);
    sj_srv_bs_buf_write_bits_u8_ra(out_buf, &bp, (uint8_t)n_out, 6u);
    for (k = 0u; k < n_out; k++)
      sj_srv_bs_buf_write_u32_wire(out_buf, &bp, out_tags[k], is_net_order);
    *io_bit_pos = bp;
    return 1;
  }
}

SJ_SRV_API int sj_srv_bs_fast_copy_reset(uint8_t *dst_data, uint32_t dst_alloc_bits,
                                         uint32_t *dst_bits_used, uint32_t *dst_read_off,
                                         const uint8_t *src_data, uint32_t src_bits_used,
                                         uint32_t *src_read_off)
{
  uint32_t nbytes;
  if (!dst_data || !dst_bits_used || !dst_read_off || !src_read_off)
    return 0;
  if (*dst_bits_used != 0u || *src_read_off != 0u)
    return 0;
  if (src_bits_used == 0u)
    return 1;
  if (!src_data || src_bits_used > dst_alloc_bits)
    return 0;
  nbytes = (src_bits_used + 7u) >> 3;
  memcpy(dst_data, src_data, nbytes);
  if ((src_bits_used & 7u) != 0u) {
    uint8_t mask = (uint8_t)(0xffu << (8u - (src_bits_used & 7u)));
    dst_data[nbytes - 1u] &= mask;
  }
  *dst_bits_used = src_bits_used;
  *src_read_off = src_bits_used;
  return 1;
}

typedef uint8_t (*srv_ent_ser_tags_fn)(void *ent, void *bs, uint8_t full_sync);
static srv_ent_ser_tags_fn g_srv_orig_ent_ser_tags = NULL;

static uint8_t sj_srv_ent_serialize_tags_hook(void *ent_ptr, void *bs_ptr, uint8_t full_sync)
{
  typedef void (*bs_realloc_fn)(void *bs, uint32_t bits_to_write);
  uint8_t *ent = (uint8_t *)ent_ptr;
  uint8_t *bs = (uint8_t *)bs_ptr;
  const SjMsvcTagSet *ts;
  const uint8_t *prev_vec;
  const uint32_t *prev_beg = NULL;
  uint32_t n_cur, n_prev = 0u, bits_used, alloc_bits, need_bits;
  int has_prev_vec = 0, is_net_order, res;

  if (sj_srv_is_pure_client() || !ent || !bs ||
      (*(const uint32_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_guard) & 1u) == 0u)
    return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);

  ts = (const SjMsvcTagSet *)(ent + 0x150);
  n_cur = ts->count;
  if (n_cur > 63u)
    return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);

  prev_vec = *(const uint8_t *const *)(ent + 0x1a0);
  if (prev_vec != NULL) {
    /* MSVC SjMsvcPtrVec layout: begin @ +0x08, end @ +0x10 */
    const uint32_t *pb = *(const uint32_t *const *)(prev_vec + 0x08);
    const uint32_t *pe = *(const uint32_t *const *)(prev_vec + 0x10);
    has_prev_vec = 1;
    if (pb && pe >= pb) {
      size_t diff = (size_t)(pe - pb);
      if (diff > 63u)
        return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);
      prev_beg = pb;
      n_prev = (uint32_t)diff;
    }
  }

  bits_used = *(const uint32_t *)(bs + 0x00);
  alloc_bits = *(const uint32_t *)(bs + 0x04);
  need_bits = 8u + n_cur * 32u;
  if (bits_used + need_bits > alloc_bits) {
    ((bs_realloc_fn)(g_srv_base + g_srv_rvas->rm3.bs_add_bits_realloc))(bs, need_bits);
    alloc_bits = *(const uint32_t *)(bs + 0x04);
  }
  is_net_order = (*(const uint8_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_flag) != 0u) ? 1 : 0;
  res = sj_srv_ent_serialize_tags_encode(
      ts->data, n_cur, prev_beg, n_prev, has_prev_vec,
      ent[0x198], (uint8_t)(ent[0x1c0] & 1u), full_sync, is_net_order,
      *(uint8_t **)(bs + 0x10), alloc_bits, &bits_used);
  if (res < 0)
    return g_srv_orig_ent_ser_tags(ent_ptr, bs_ptr, full_sync);
  /* Match stock 0x101374: clear dirty flag when both cur and prev are empty. */
  if (n_cur == 0u && (!has_prev_vec || n_prev == 0u) &&
      !(((ent[0x1c0] & 1u) == 0u || full_sync == 0u) && ent[0x198] == 0u)) {
    ent[0x198] = 0u;
  }
  *(uint32_t *)(bs + 0x00) = bits_used;
  return (uint8_t)res;
}

static void sj_srv_bs_write_bs_fast(void *dst_ptr, void *src_ptr)
{
  typedef void (*bs_write_bs_fn)(void *dst, void *src);
  if (dst_ptr && src_ptr) {
    uint8_t *dst = (uint8_t *)dst_ptr;
    uint8_t *src = (uint8_t *)src_ptr;
    if (sj_srv_bs_fast_copy_reset(*(uint8_t **)(dst + 0x10),
                                  *(const uint32_t *)(dst + 0x04),
                                  (uint32_t *)(dst + 0x00),
                                  (uint32_t *)(dst + 0x08),
                                  *(const uint8_t *const *)(src + 0x10),
                                  *(const uint32_t *)(src + 0x00),
                                  (uint32_t *)(src + 0x08))) {
      return;
    }
  }
  ((bs_write_bs_fn)(g_srv_base + g_srv_rvas->rm3.bs_write_bs))(dst_ptr, src_ptr);
}

static int sj_srv_netcomp_serialize_hook(void *rep_ptr, void *sp_ptr)
{
  typedef void (*ent_ser_fn)(void *ent, void *bs, uint8_t full_sync);
  typedef void *(*comp_getnet_fn)(void *comp);
  typedef uint8_t (*comp_uses32_fn)(void *net_if);
  typedef void (*comp_ser_fn)(void *net_if, void *bs, uint8_t full_sync);
  typedef void (*bs_write_bits_fn)(void *bs, const uint8_t *in, uint32_t bits, uint8_t right_align);
  uint8_t *rep = (uint8_t *)rep_ptr;
  uint8_t *sp = (uint8_t *)sp_ptr;
  const uint8_t *nm;
  uint8_t *ent, *bs;
  int is_net_order, is_initial;
  uint32_t last_nonzero_bits = 0u;
  uint8_t pending_hdrs[32];
  uint32_t n_pending = 0u;
  void **cbeg, **cend;

  if (sj_srv_is_pure_client() || !rep || !sp)
    return g_srv_orig_nc_serialize(rep_ptr, sp_ptr);

  /* Opt 14 v4: Accelerate BOTH incremental sync AND initial full-sync (whenLastSerialized == 0). */
  is_initial = (*(const uint64_t *)(sp + 0x150) == 0ULL) ? 1 : 0;
  if ((is_initial && !g_srv_rm3_full_enabled) ||
      *(const uint32_t *)(rep + 0x2e8) != 0u ||
      *(const uint32_t *)(rep + 0x1c8) != 0u ||
      (*(const uint32_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_guard) & 1u) == 0u) {
    return g_srv_orig_nc_serialize(rep_ptr, sp_ptr);
  }

  nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  if (!nm || nm[0x308] != 0u)
    return 5; /* RM3SR_DO_NOT_SERIALIZE */

  ent = *(uint8_t **)(rep - 0x08);
  if (!ent)
    return g_srv_orig_nc_serialize(rep_ptr, sp_ptr);

  is_net_order = (*(const uint8_t *)(g_srv_base + g_srv_rvas->rm3.bs_netorder_flag) != 0u) ? 1 : 0;
  bs = rep + 0x1c8;
  *(uint32_t *)(rep + 0x2e8) = is_initial ? 1u : 2u; /* 1=initial, 2=incremental */

  /* 1. Entity tags & NetVars section (16-bit header). */
  if (!is_initial &&
      sj_srv_rm3_ent_header_is_clean(ent[0x198], ent[0x1c1],
                                     *(const uint64_t *)(ent + 0x1b8))) {
    pending_hdrs[n_pending++] = 0u;
  } else {
    uint32_t hdr_pos = 0u, bits_before, bits_after;
    sj_srv_bs_write_aligned_zeros(bs, 2u);
    bits_before = *(const uint32_t *)(bs + 0x00);
    ((ent_ser_fn)(g_srv_base + g_srv_rvas->rm3.ent_serialize_fn))(ent, bs, (uint8_t)is_initial);
    bits_after = *(const uint32_t *)(bs + 0x00);
    if (bits_after != bits_before) {
      uint32_t delta = bits_after - bits_before;
      if (delta <= 0xffffu) {
        sj_srv_rm3_bs_write_len_hdr(*(uint8_t **)(bs + 0x10), hdr_pos, delta, 0, is_net_order);
        last_nonzero_bits = bits_after;
      } else {
        *(uint32_t *)(bs + 0x00) = bits_before;
      }
    }
  }

  /* 2. Component loop: skip non-networked, defer clean networked headers (incremental only),
        serialize dirty/initial networked components with inline length backpatch. */
  cbeg = *(void ***)(ent + 0x100);
  cend = *(void ***)(ent + 0x108);
  for (; cbeg < cend; cbeg++) {
    uint8_t *comp = (uint8_t *)(*cbeg);
    void *const *vtbl = *(void *const *const *)comp;
    void *getnet = vtbl[0x80 / sizeof(void *)];
    if (getnet == (void *)(g_srv_base + g_srv_rvas->rm3.comp_getnet_null))
      continue;
    if (!is_initial && sj_srv_rm3_comp_is_clean(comp, g_srv_base)) {
      int u32 = sj_srv_rm3_comp_uses_u32_size(comp, g_srv_base);
      if (u32 >= 0) {
        if (n_pending == sizeof(pending_hdrs)) {
          uint32_t k;
          for (k = 0u; k < n_pending; k++)
            sj_srv_bs_write_aligned_zeros(bs, pending_hdrs[k] ? 4u : 2u);
          n_pending = 0u;
        }
        pending_hdrs[n_pending++] = (uint8_t)u32;
        continue;
      }
    }
    {
      uint8_t *net_if = (getnet == (void *)(g_srv_base + g_srv_rvas->rm3.comp_getnet_this))
          ? comp
          : (uint8_t *)((comp_getnet_fn)getnet)(comp);
      if (!net_if)
        continue;
      {
        uint32_t k;
        for (k = 0u; k < n_pending; k++)
          sj_srv_bs_write_aligned_zeros(bs, pending_hdrs[k] ? 4u : 2u);
        n_pending = 0u;
      }
      {
        void *const *nvtbl = *(void *const *const *)net_if;
        void *u32_fn = nvtbl[0x90 / sizeof(void *)];
        int is32;
        uint32_t hdr_pos, bits_before, bits_after;
        if (u32_fn == (void *)(g_srv_base + g_srv_rvas->rm3.comp_uses32_false))
          is32 = 0;
        else if (u32_fn == (void *)(g_srv_base + g_srv_rvas->rm3.comp_uses32_true))
          is32 = 1;
        else
          is32 = (((comp_uses32_fn)u32_fn)(net_if) != 0u) ? 1 : 0;
        hdr_pos = (*(const uint32_t *)(bs + 0x00) + 7u) & ~7u;
        sj_srv_bs_write_aligned_zeros(bs, is32 ? 4u : 2u);
        bits_before = *(const uint32_t *)(bs + 0x00);
        ((comp_ser_fn)nvtbl[0x98 / sizeof(void *)])(net_if, bs, (uint8_t)is_initial);
        bits_after = *(const uint32_t *)(bs + 0x00);
        if (bits_after != bits_before) {
          uint32_t delta = bits_after - bits_before;
          if (!is32 && delta > 0xffffu) {
            *(uint32_t *)(bs + 0x00) = bits_before;
          } else {
            sj_srv_rm3_bs_write_len_hdr(*(uint8_t **)(bs + 0x10), hdr_pos,
                                        delta, is32, is_net_order);
            last_nonzero_bits = bits_after;
          }
        }
      }
    }
  }

  /* 3. Trim all trailing zero-length headers (pending_hdrs never written!). */
  *(uint32_t *)(bs + 0x00) = last_nonzero_bits;
  if (last_nonzero_bits == 0u)
    return 5; /* RM3SR_DO_NOT_SERIALIZE */

  /* Copy cached BitStream into sp->outputBitstream[0] (exact match 0x09dbca). */
  ((bs_write_bits_fn)(g_srv_base + g_srv_rvas->rm3.bs_write_bits))(
      sp, *(const uint8_t *const *)(bs + 0x10), last_nonzero_bits, 0u);
  *(uint32_t *)(sp + 0x134) = 3u;
  *(uint32_t *)(sp + 0x13c) = 0u;
  return 1;
}

static void sj_srv_netcomp_postser_hook(void *rep_ptr)
{
  typedef void *(*comp_getnet_fn)(void *comp);
  typedef void (*comp_postser_fn)(void *net_if);
  typedef void (*ent_postser_fn)(void *ent);
  uint8_t *rep = (uint8_t *)rep_ptr;
  const uint8_t *nm;
  uint8_t *ent;

  if (sj_srv_is_pure_client() || !rep) {
    g_srv_orig_nc_postser(rep_ptr);
    return;
  }
  nm = *(const uint8_t *const *)(g_srv_base + g_srv_rvas->g_netmgr);
  if (!nm || nm[0x308] != 0u)
    return;
  ent = *(uint8_t **)(rep - 0x08);
  if (!ent || ent[0x20c] != 0u)
    return;
  /* Opt 14 v4: O(1) clean PostSerialize skip when incremental sync wrote 0 bits
     and entity tags/NetVars only need the stock 0x1c1=0x02 re-arm. */
  {
    int ent_rearm_only = sj_srv_rm3_ent_postser_rearm_only(
        ent[0x198], ent[0x1c1], *(const uint64_t *)(ent + 0x1b8));
    if (g_srv_rm3_full_enabled &&
        sj_srv_rm3_postser_can_skip_clean(*(const uint32_t *)(rep + 0x2e8),
                                          *(const uint32_t *)(rep + 0x1c8),
                                          ent[0x198], ent_rearm_only ? 0u : 1u)) {
      ent[0x1c1] = 0x02u; /* Match stock cEntity::PostSerialize (0x1027d6) re-arm! */
      *(uint32_t *)(rep + 0x2e8) = 0u;
      *(uint32_t *)(rep + 0x1c8) = 0u;
      *(uint32_t *)(rep + 0x1d0) = 0u;
      return;
    }
    {
      void **cbeg = *(void ***)(ent + 0x100);
      void **cend = *(void ***)(ent + 0x108);
      for (; cbeg < cend; cbeg++) {
        uint8_t *comp = (uint8_t *)(*cbeg);
        if (sj_srv_rm3_comp_postser_inline(comp, g_srv_base))
          continue;
        {
          void *const *vtbl = *(void *const *const *)comp;
          void *net_if = ((comp_getnet_fn)vtbl[0x80 / sizeof(void *)])(comp);
          if (net_if) {
            void *const *nvtbl = *(void *const *const *)net_if;
            ((comp_postser_fn)nvtbl[0xa8 / sizeof(void *)])(net_if);
          }
        }
      }
    }
    if (!g_srv_rm3_full_enabled || !ent_rearm_only) {
      ((ent_postser_fn)(g_srv_base + g_srv_rvas->rm3.ent_postser_fn))(ent);
    } else {
      ent[0x1c1] = 0x02u; /* Match stock cEntity::PostSerialize (0x1027d6) re-arm! */
    }
  }
  if (*(const uint32_t *)(rep + 0x2e8) != 0u) {
    *(uint32_t *)(rep + 0x2e8) = 0u;
    /* Inline BitStream::Reset (0x325bc0): numberOfBitsUsed=0, readOffset=0 */
    *(uint32_t *)(rep + 0x1c8) = 0u;
    *(uint32_t *)(rep + 0x1d0) = 0u;
  }
}

#include "pre_serialized.inc"
