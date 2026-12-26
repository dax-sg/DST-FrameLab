/* =========================================================================
** Opt 11: Win32 Mmap ZIP O(1) EOCD/CD Reader + Reusable LLP64 Zlib Engine
** ========================================================================= */

static inline uint16_t sj_rd16le(const uint8_t *p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t sj_rd32le(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static uint32_t sj_zip_path_hash(const char *s, size_t len)
{
  uint32_t h = 2166136261U;
  size_t i;
  for (i = 0; i < len; i++) {
    uint8_t c = (uint8_t)s[i];
    if (c == '\\') c = '/';
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + 32);
    h ^= c;
    h *= 16777619U;
  }
  return h ? h : 1U;
}

static int sj_zip_path_eq(const char *a, size_t alen, const char *b, size_t blen)
{
  size_t i;
  if (alen != blen)
    return 0;
  for (i = 0; i < alen; i++) {
    uint8_t ca = (uint8_t)a[i];
    uint8_t cb = (uint8_t)b[i];
    if (ca == '\\') ca = '/';
    if (cb == '\\') cb = '/';
    if (ca >= 'A' && ca <= 'Z') ca = (uint8_t)(ca + 32);
    if (cb >= 'A' && cb <= 'Z') cb = (uint8_t)(cb + 32);
    if (ca != cb)
      return 0;
  }
  return 1;
}

SJ_SRV_API void sj_srv_zip_free(SjWinZipIndex *idx)
{
  if (!idx) return;
  free(idx->slots);
  memset(idx, 0, sizeof(*idx));
}

SJ_SRV_API int sj_srv_zip_parse(SjWinZipIndex *idx, const uint8_t *buf, size_t sz)
{
  size_t min_pos, pos;
  int found = 0;
  uint16_t nentries;
  uint32_t cd_size, cd_off;
  uint32_t cap, mask, i;
  size_t cur;

  memset(idx, 0, sizeof(*idx));
  if (!buf || sz < 22)
    return 0;

  min_pos = (sz > 65557) ? (sz - 65557) : 0;
  pos = sz - 22;
  for (;;) {
    if (sj_rd32le(buf + pos) == 0x06054b50U) {
      uint16_t comment_len = sj_rd16le(buf + pos + 20);
      if (pos + 22 + comment_len == sz) {
        found = 1;
        break;
      }
    }
    if (pos == min_pos)
      break;
    pos--;
  }
  if (!found)
    return 0;

  /* Reject multi-disk / ZIP64 sentinels cleanly. */
  if (sj_rd16le(buf + pos + 4) != 0 || sj_rd16le(buf + pos + 6) != 0)
    return 0;
  nentries = sj_rd16le(buf + pos + 10);
  cd_size  = sj_rd32le(buf + pos + 12);
  cd_off   = sj_rd32le(buf + pos + 16);
  if (nentries == 0xffffU || cd_size == 0xffffffffU || cd_off == 0xffffffffU)
    return 0;
  if (sj_rd16le(buf + pos + 8) != nentries || (uint64_t)cd_off + cd_size > pos)
    return 0;

  cap = 64U;
  while (cap < (uint32_t)nentries * 2U) {
    if (cap > 0x1000000U)
      return 0;
    cap <<= 1;
  }
  idx->slots = (SjWinZipEntry *)calloc(cap, sizeof(SjWinZipEntry));
  if (!idx->slots)
    return 0;
  idx->base = buf;
  idx->size = sz;
  idx->data_end = cd_off;
  idx->cap  = cap;
  idx->mask = mask = cap - 1;

  cur = cd_off;
  for (i = 0; i < nentries; i++) {
    uint16_t method, nlen, elen, clen;
    uint32_t csz, usz, lhoff, h, slot;
    if (cur + 46 > (size_t)cd_off + cd_size) {
      sj_srv_zip_free(idx);
      return 0;
    }
    if (sj_rd32le(buf + cur) != 0x02014b50U) {
      sj_srv_zip_free(idx);
      return 0;
    }
    method = sj_rd16le(buf + cur + 10);
    csz    = sj_rd32le(buf + cur + 20);
    usz    = sj_rd32le(buf + cur + 24);
    nlen   = sj_rd16le(buf + cur + 28);
    elen   = sj_rd16le(buf + cur + 30);
    clen   = sj_rd16le(buf + cur + 32);
    lhoff  = sj_rd32le(buf + cur + 42);
    if (cur + 46 + nlen + elen + clen > (size_t)cd_off + cd_size) {
      sj_srv_zip_free(idx);
      return 0;
    }
    /* Do not cache ambiguous entries, encryption, other disks or ZIP64. */
    if (!nlen || csz == 0xffffffffU || usz == 0xffffffffU || lhoff >= cd_off ||
        (sj_rd16le(buf + cur + 8) & ~0x080eU) || sj_rd16le(buf + cur + 34) ||
        memchr(buf + cur + 46, 0, nlen)) {
      sj_srv_zip_free(idx);
      return 0;
    }
    {
      h = sj_zip_path_hash((const char *)(buf + cur + 46), nlen);
      slot = h & mask;
      while (idx->slots[slot].hash != 0) {
        const SjWinZipEntry *old = &idx->slots[slot];
        if (old->hash == h &&
            sj_zip_path_eq((const char *)(buf + old->name_off), old->name_len,
                           (const char *)(buf + cur + 46), nlen)) {
          sj_srv_zip_free(idx);
          return 0;
        }
        slot = (slot + 1) & mask;
      }
      idx->slots[slot].hash          = h;
      idx->slots[slot].local_hdr_off = lhoff;
      idx->slots[slot].comp_size     = csz;
      idx->slots[slot].uncomp_size   = usz;
      idx->slots[slot].method        = method;
      idx->slots[slot].flags         = sj_rd16le(buf + cur + 8);
      idx->slots[slot].name_len      = nlen;
      idx->slots[slot].name_off      = (uint32_t)(cur + 46);
      idx->count++;
    }
    cur += 46U + nlen + elen + clen;
  }
  return 1;
}

SJ_SRV_API const SjWinZipEntry *sj_srv_zip_find(const SjWinZipIndex *idx,
                                                const char *path)
{
  size_t len;
  uint32_t h, slot;

  if (!idx || !idx->slots || !path)
    return NULL;
  len = strlen(path);
  h = sj_zip_path_hash(path, len);
  slot = h & idx->mask;
  while (idx->slots[slot].hash != 0) {
    const SjWinZipEntry *e = &idx->slots[slot];
    if (e->hash == h &&
        sj_zip_path_eq((const char *)(idx->base + e->name_off), e->name_len, path, len)) {
      return e;
    }
    slot = (slot + 1) & idx->mask;
  }
  return NULL;
}

SJ_SRV_API int sj_srv_zip_get_data_slice(const SjWinZipIndex *idx,
                                         const SjWinZipEntry *ent,
                                         const uint8_t **out_ptr,
                                         uint32_t *out_comp_size)
{
  size_t lh, data_off;
  uint16_t nlen, elen;

  if (!idx || !idx->base || !ent || !out_ptr || !out_comp_size)
    return 0;
  lh = ent->local_hdr_off;
  if (lh + 30 > idx->size || sj_rd32le(idx->base + lh) != 0x04034b50U)
    return 0;
  nlen = sj_rd16le(idx->base + lh + 26);
  elen = sj_rd16le(idx->base + lh + 28);
  data_off = lh + 30 + nlen + elen;
  /* A central directory record alone cannot authorize a local read. */
  if (data_off + ent->comp_size > idx->data_end || nlen != ent->name_len ||
      (ent->method != 0 && ent->method != 8) ||
      (ent->method == 0 && ent->uncomp_size != ent->comp_size) ||
      sj_rd16le(idx->base + lh + 8) != ent->method ||
      sj_rd16le(idx->base + lh + 6) != ent->flags ||
      memcmp(idx->base + lh + 30, idx->base + ent->name_off, nlen))
    return 0;
  if (!(sj_rd16le(idx->base + lh + 6) & 8u) &&
      (sj_rd32le(idx->base + lh + 18) != ent->comp_size ||
       sj_rd32le(idx->base + lh + 22) != ent->uncomp_size))
    return 0;
  *out_ptr = idx->base + data_off;
  *out_comp_size = ent->comp_size;
  return 1;
}

/* Built-in DST zlib 1.2.3 function pointers (verified in Opt 11 init). */
typedef int (*srv_z_inflate_init2_fn)(SjZStreamWin64 *strm, int wbits,
                                      const char *version, int stream_size);
typedef int (*srv_z_inflate_reset_fn)(SjZStreamWin64 *strm);
typedef int (*srv_z_inflate_fn)(SjZStreamWin64 *strm, int flush);
typedef int (*srv_z_inflate_end_fn)(SjZStreamWin64 *strm);

FL_GLOBAL srv_z_inflate_init2_fn g_srv_z_init2 FL_INIT(NULL);
FL_GLOBAL srv_z_inflate_reset_fn g_srv_z_reset FL_INIT(NULL);
FL_GLOBAL srv_z_inflate_fn       g_srv_z_inflate FL_INIT(NULL);
FL_GLOBAL srv_z_inflate_end_fn   g_srv_z_end FL_INIT(NULL);
FL_GLOBAL int                    g_srv_zlib_verified FL_INIT(0);

FL_GLOBAL lua_CFunction          g_srv_orig_kleiloadlua FL_INIT(NULL);
FL_GLOBAL SRWLOCK                g_srv_zip_lock FL_INIT(SRWLOCK_INIT);
FL_GLOBAL int                    g_srv_zip_init_done FL_INIT(0);
FL_GLOBAL HANDLE                 g_srv_zip_hfile FL_INIT(INVALID_HANDLE_VALUE);
FL_GLOBAL HANDLE                 g_srv_zip_hmap FL_INIT(NULL);
FL_GLOBAL const uint8_t         *g_srv_zip_view FL_INIT(NULL);
FL_GLOBAL SjWinZipIndex          g_srv_scripts_zip;
FL_GLOBAL SjZStreamWin64         g_srv_zstrm;
FL_GLOBAL int                    g_srv_zstrm_ready FL_INIT(0);
FL_GLOBAL uint8_t               *g_srv_inflate_buf FL_INIT(NULL);
FL_GLOBAL size_t                 g_srv_inflate_cap FL_INIT(0);

static int sj_srv_zip_try_open_scripts(void)
{
  static const char *const candidates[] = {
    "../data/databundles/scripts.zip",
    "data/databundles/scripts.zip"
  };
  size_t i;

  if (g_srv_zip_init_done)
    return (g_srv_scripts_zip.slots != NULL);
  g_srv_zip_init_done = 1;

  for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
    LARGE_INTEGER fsz;
    HANDLE hf = CreateFileA(candidates[i], GENERIC_READ, FILE_SHARE_READ,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
      continue;
    if (!GetFileSizeEx(hf, &fsz) || fsz.QuadPart < 22 || fsz.QuadPart > (256LL << 20)) {
      CloseHandle(hf);
      continue;
    }
    HANDLE hm = CreateFileMappingA(hf, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hm) {
      CloseHandle(hf);
      continue;
    }
    const uint8_t *view = (const uint8_t *)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 0);
    if (!view) {
      CloseHandle(hm);
      CloseHandle(hf);
      continue;
    }
    if (!sj_srv_zip_parse(&g_srv_scripts_zip, view, (size_t)fsz.QuadPart)) {
      UnmapViewOfFile(view);
      CloseHandle(hm);
      CloseHandle(hf);
      continue;
    }
    g_srv_zip_hfile = hf;
    g_srv_zip_hmap  = hm;
    g_srv_zip_view  = view;
    return 1;
  }
  return 0;
}

static int sj_srv_loose_file_exists(const char *rel_path)
{
  char buf[512];
  if (GetFileAttributesA(rel_path) != INVALID_FILE_ATTRIBUTES)
    return 1;
  if (snprintf(buf, sizeof(buf), "../data/%s", rel_path) < (int)sizeof(buf) &&
      GetFileAttributesA(buf) != INVALID_FILE_ATTRIBUTES)
    return 1;
  if (snprintf(buf, sizeof(buf), "data/%s", rel_path) < (int)sizeof(buf) &&
      GetFileAttributesA(buf) != INVALID_FILE_ATTRIBUTES)
    return 1;
  return 0;
}

static int sj_srv_kleiloadlua_hook(lua_State *L)
{
  FL_ROUTE(3,NULL,L,0);
  if (!fl_vm_ok(L)) return g_srv_orig_kleiloadlua(L);
  size_t len=0;
  const char *fname = luaL_checklstring(L, 1, &len);
  const char *modname = luaL_optlstring(L, 2, NULL, NULL);
  const char *assetname = luaL_optlstring(L, 3, NULL, NULL);

  /* Fall back to stock for mod-manifest loads or non-scripts/ paths. */
  if (!fname || modname || len<9 || len>440 || len!=strlen(fname) ||
      (assetname && strcmp(assetname,fname)!=0) ||
      strstr(fname, "..") || strchr(fname, ':') || strchr(fname, '\\') ||
      strncmp(fname, "scripts/", 8) != 0)
    return g_srv_orig_kleiloadlua(L);

  if (sj_srv_loose_file_exists(fname))
    return g_srv_orig_kleiloadlua(L);

  if (!TryAcquireSRWLockExclusive(&g_srv_zip_lock))
    return g_srv_orig_kleiloadlua(L);
  if (!sj_srv_zip_try_open_scripts()) {
    ReleaseSRWLockExclusive(&g_srv_zip_lock);
    return g_srv_orig_kleiloadlua(L);
  }

  {
    const SjWinZipEntry *ent = sj_srv_zip_find(&g_srv_scripts_zip, fname);
    const uint8_t *comp_ptr = NULL;
    uint32_t comp_sz = 0;
    const char *lua_buf = NULL;
    size_t lua_len = 0;
    int ok = 0;

    if (ent && ent->uncomp_size <= (32U << 20) &&
        sj_srv_zip_get_data_slice(&g_srv_scripts_zip, ent, &comp_ptr, &comp_sz)) {
      if (ent->method == 0 && comp_sz == ent->uncomp_size) {
        lua_buf = (const char *)comp_ptr;
        lua_len = ent->uncomp_size;
        ok = 1;
      } else if (ent->method == 8 && g_srv_zlib_verified) {
        size_t need = (size_t)ent->uncomp_size + 1U;
        if (need > g_srv_inflate_cap) {
          size_t new_cap = g_srv_inflate_cap ? g_srv_inflate_cap : 65536U;
          while (new_cap < need)
            new_cap *= 2U;
          uint8_t *nb = (uint8_t *)realloc(g_srv_inflate_buf, new_cap);
          if (nb) {
            g_srv_inflate_buf = nb;
            g_srv_inflate_cap = new_cap;
          }
        }
        if (g_srv_inflate_buf && g_srv_inflate_cap >= need) {
          int zrc;
          if (!g_srv_zstrm_ready) {
            memset(&g_srv_zstrm, 0, sizeof(g_srv_zstrm));
            zrc = g_srv_z_init2(&g_srv_zstrm, -15, "1.2.3", (int)sizeof(SjZStreamWin64));
            if (zrc == 0)
              g_srv_zstrm_ready = 1;
          } else {
            zrc = g_srv_z_reset(&g_srv_zstrm);
          }
          if (g_srv_zstrm_ready && zrc == 0) {
            g_srv_zstrm.next_in   = comp_ptr;
            g_srv_zstrm.avail_in  = comp_sz;
            g_srv_zstrm.next_out  = g_srv_inflate_buf;
            g_srv_zstrm.avail_out = ent->uncomp_size;
            zrc = g_srv_z_inflate(&g_srv_zstrm, 4 /* Z_FINISH */);
            if (zrc == 1 /* Z_STREAM_END */ && g_srv_zstrm.total_out == ent->uncomp_size) {
              g_srv_inflate_buf[ent->uncomp_size] = 0;
              lua_buf = (const char *)g_srv_inflate_buf;
              lua_len = ent->uncomp_size;
              ok = 1;
            } else {
              g_srv_z_end(&g_srv_zstrm);
              g_srv_zstrm_ready = 0;
            }
          }
        }
      }
    }

    if (ok) {
      char stack_copy[16384];
      char *heap_copy = NULL;
      const char *load_src = lua_buf;
      int lrc;

      /* Release SRWLOCK BEFORE calling any Lua API (luaL_loadbuffer can
         longjmp on OOM; STORED view is immutable, DEFLATE buffer is shared). */
      if (ent->method == 8) {
        if (lua_len <= sizeof(stack_copy)) {
          memcpy(stack_copy, lua_buf, lua_len);
          load_src = stack_copy;
        } else {
          heap_copy = (char *)malloc(lua_len);
          if (heap_copy) {
            memcpy(heap_copy, lua_buf, lua_len);
            load_src = heap_copy;
          } else {
            ReleaseSRWLockExclusive(&g_srv_zip_lock);
            return g_srv_orig_kleiloadlua(L);
          }
        }
      }
      ReleaseSRWLockExclusive(&g_srv_zip_lock);

      lrc = luaL_loadbuffer(L, load_src, lua_len, fname);
      free(heap_copy);
      if (lrc != 0) {
        lua_pop(L,1);
        return g_srv_orig_kleiloadlua(L);
      }
      lua_setfuncchunkname(L, -1, fname);
      ++fl_zip_hits;
      return 1;
    }
  }

  ReleaseSRWLockExclusive(&g_srv_zip_lock);
  return g_srv_orig_kleiloadlua(L);
}

static int sj_srv_install_opt11_loadlua(void)
{
  static const uint8_t sig_reset[8]   = {0x48, 0x85, 0xc9, 0x74, 0x5a, 0x48, 0x8b, 0x51};
  static const uint8_t sig_init2[8]   = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83};
  static const uint8_t sig_inflate[8] = {0x89, 0x54, 0x24, 0x10, 0x53, 0x41, 0x55, 0x41};
  static const uint8_t sig_end[8]     = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_kll[16]    = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
  };
  uintptr_t orig = 0;

  if (!sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate_reset, sig_reset, 8, "zlib::inflateReset") ||
      !sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate_init2, sig_init2, 8, "zlib::inflateInit2_") ||
      !sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate, sig_inflate, 8, "zlib::inflate") ||
      !sj_srv_verify_bytes(g_srv_rvas->zip.zlib_inflate_end, sig_end, 8, "zlib::inflateEnd")) {
    return 0;
  }
  g_srv_z_reset   = (srv_z_inflate_reset_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate_reset);
  g_srv_z_init2   = (srv_z_inflate_init2_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate_init2);
  g_srv_z_inflate = (srv_z_inflate_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate);
  g_srv_z_end     = (srv_z_inflate_end_fn)(g_srv_base + g_srv_rvas->zip.zlib_inflate_end);
  g_srv_zlib_verified = 1;

  if (!sj_srv_install_detour(g_srv_rvas->zip.kleiloadlua, sig_kll, sizeof(sig_kll), 10,
                             (uintptr_t)sj_srv_kleiloadlua_hook, &orig,
                             "kleiloadlua")) {
    return 0;
  }
  g_srv_orig_kleiloadlua = (lua_CFunction)orig;
  return 1;
}

