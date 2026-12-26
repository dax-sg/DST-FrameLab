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
#if FL_ROLE_CLIENT
      if (g_bloom.count == 0 && !g_bloom.fullscreen) {
        fl_render_count(&fl_bloom_skip);
        return;
      }
#else
      if (g_bloom.count == 0 && !g_bloom.fullscreen)
        return;
#endif /* FL_ROLE_CLIENT */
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

  if (!sj_srv_verify_bytes(FL_RVA_SET_RT, sig_set_rt, sizeof(sig_set_rt), "SetRenderTarget") ||
      !sj_srv_verify_bytes(FL_RVA_GET_MATRIX, sig_get_mat, sizeof(sig_get_mat), "GetMatrix") ||
      !sj_srv_verify_bytes(FL_RVA_ANY_BLOOM, sig_bloom_sym, sizeof(sig_bloom_sym), "DoesAnimHaveAnyBloomingSymbol") ||
      !sj_srv_verify_vtable_slot(FL_RVA_ANIM_VT, 0, FL_RVA_RENDER_ANIM, "cRenderAnimData::Render") ||
      !sj_srv_verify_vtable_slot(FL_RVA_VFX_VT, 0, FL_RVA_RENDER_VFX, "cVFXEffect::Render") ||
      !sj_srv_verify_vtable_slot(FL_RVA_IMAGE_VT, 0, FL_RVA_RENDER_IMAGE, "cImageDrawable::Render")) {
    return 0;
  }

  sj_bloom_reset(&g_bloom);
  g_get_matrix      = (get_matrix_fn)(g_opt_exe_base + FL_RVA_GET_MATRIX);
  g_does_anim_bloom = (does_anim_bloom_fn)(g_opt_exe_base + FL_RVA_ANY_BLOOM);

  if (!sj_srv_install_detour(FL_RVA_SET_RT, sig_set_rt, sizeof(sig_set_rt), 5,
                             (uintptr_t)sj_set_render_target_hook, &o_rt,
                             "SetRenderTarget")) {
    return 0;
  }
  g_orig_set_render_target = (set_render_target_fn)o_rt;

  if (!sj_srv_patch_vtable_slot(FL_RVA_VFX_VT, 0, FL_RVA_RENDER_VFX,
                                (uintptr_t)sj_vfx_render_bloom_hook, &o_vfx,
                                "cVFXEffect::Render")) {
    return 0;
  }
  g_orig_vfx_render = (drawable_render_fn)o_vfx;

  if (!sj_srv_patch_vtable_slot(FL_RVA_IMAGE_VT, 0, FL_RVA_RENDER_IMAGE,
                                (uintptr_t)sj_image_render_bloom_hook, &o_img,
                                "cImageDrawable::Render")) {
    return 0;
  }
  g_orig_image_render = (drawable_render_fn)o_img;

  if (!sj_srv_patch_vtable_slot(FL_RVA_ANIM_VT, 0, FL_RVA_RENDER_ANIM,
                                (uintptr_t)sj_anim_render_bloom_hook, &o_anim,
                                "cRenderAnimData::Render")) {
    return 0;
  }
  g_orig_anim_render = (drawable_render_fn)o_anim;

  return 1;
}

