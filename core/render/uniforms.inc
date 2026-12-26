/* =========================================================================
** Opt 8: GLES2 Uniform Value Cache + Hash-Slot Cache + fastanim_bones Trim
** ========================================================================= */

typedef void (*gl_use_program_fn)(uint32_t program);
typedef void (*gl_uniform1f_fn)(int32_t location, float v0);
typedef void (*gl_uniform_fv_fn)(int32_t location, int32_t count, const float *value);
typedef void (*gl_uniform_mat_fv_fn)(int32_t location, int32_t count,
                                     uint8_t transpose, const float *value);

typedef void (*apply_uniform_list_fn)(void *stage, void *defs_vec,
                                      void *utable, void *render_state);
typedef void (*apply_uniforms_fn)(void *shader, void *utable, void *render_state);

typedef void (*draw_anim_frame_fn)(
  void *a1, const uint8_t *frame, uintptr_t a3, uintptr_t a4,
  uintptr_t a5,  uintptr_t a6,  uintptr_t a7,  uintptr_t a8,
  uintptr_t a9,  uintptr_t a10, uintptr_t a11, uintptr_t a12,
  uintptr_t a13, uintptr_t a14, uintptr_t a15, uintptr_t a16,
  uintptr_t a17, uintptr_t a18, uintptr_t a19, uintptr_t a20,
  uintptr_t a21, uintptr_t a22, uintptr_t a23, uintptr_t a24,
  uintptr_t a25, uintptr_t a26);

static gl_use_program_fn    *g_iat_glUseProgram = NULL;
static gl_uniform1f_fn      *g_iat_glUniform1f = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform1fv = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform2fv = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform3fv = NULL;
static gl_uniform_fv_fn     *g_iat_glUniform4fv = NULL;
static gl_uniform_mat_fv_fn *g_iat_glUniformMatrix2fv = NULL;
static gl_uniform_mat_fv_fn *g_iat_glUniformMatrix3fv = NULL;
static gl_uniform_mat_fv_fn *g_iat_glUniformMatrix4fv = NULL;

static apply_uniform_list_fn g_orig_apply_uniform_list = NULL;
static apply_uniforms_fn     g_orig_apply_uniforms = NULL;
static draw_anim_frame_fn    g_orig_draw_anim_frame = NULL;

static SjUniformValCache  g_uc_val_cache;
static SjUniformSlotCache g_uc_slot_cache;
#if FL_ROLE_CLIENT
#include "../../client/src/render130.inc"
#endif /* FL_ROLE_CLIENT */

static inline int sj_get_fastanim_bone_count(void)
{
  if (g_fastanim_tls_idx == TLS_OUT_OF_INDEXES)
    return 0;
  return (int)(intptr_t)TlsGetValue(g_fastanim_tls_idx);
}

static inline void sj_set_fastanim_bone_count(int count)
{
  if (g_fastanim_tls_idx != TLS_OUT_OF_INDEXES)
    TlsSetValue(g_fastanim_tls_idx, (LPVOID)(intptr_t)count);
}

#if FL_ROLE_CLIENT
#include "../../client/src/scenery.inc"
#include "../../client/src/mesh.inc"
#endif /* FL_ROLE_CLIENT */
static void sj_draw_anim_frame_hook(
  void *a1, const uint8_t *frame, uintptr_t a3, uintptr_t a4,
  uintptr_t a5,  uintptr_t a6,  uintptr_t a7,  uintptr_t a8,
  uintptr_t a9,  uintptr_t a10, uintptr_t a11, uintptr_t a12,
  uintptr_t a13, uintptr_t a14, uintptr_t a15, uintptr_t a16,
  uintptr_t a17, uintptr_t a18, uintptr_t a19, uintptr_t a20,
  uintptr_t a21, uintptr_t a22, uintptr_t a23, uintptr_t a24,
  uintptr_t a25, uintptr_t a26)
{
  int prev = sj_get_fastanim_bone_count();
#if FL_ROLE_CLIENT
  uint64_t start=__atomic_load_n(&fl_uniforms,__ATOMIC_RELAXED);
  ++fl_anim_nesting;
#endif /* FL_ROLE_CLIENT */
  int next = 0;

  if (frame) {
    uint32_t n = *(const uint32_t *)(frame + 0x20);
    next = sj_fastanim_bone_vec4_count_from_n(n);
  }
  sj_set_fastanim_bone_count(next);
#if FL_ROLE_CLIENT
  if(!__atomic_load_n(&mx_enabled,__ATOMIC_ACQUIRE) || !mx_frame(1u,MX_PASS(frame)))
    g_orig_draw_anim_frame(a1, frame, a3, a4,
                         a5, a6, a7, a8, a9, a10, a11, a12,
                         a13, a14, a15, a16, a17, a18, a19, a20,
                         a21, a22, a23, a24, a25, a26);
  sj_set_fastanim_bone_count(prev);
  fl_render_count(&fl_anim_draws);
  if(--fl_anim_nesting==0)
    fl_graphics_add(&fl_anim_uniforms,__atomic_load_n(&fl_uniforms,__ATOMIC_RELAXED)-start);
#else
  g_orig_draw_anim_frame(a1, frame, a3, a4,
                         a5, a6, a7, a8, a9, a10, a11, a12,
                         a13, a14, a15, a16, a17, a18, a19, a20,
                         a21, a22, a23, a24, a25, a26);
  sj_set_fastanim_bone_count(prev);
#endif /* FL_ROLE_CLIENT */
}

static void sj_apply_uniform_list_opt(const void *shader, uint32_t gl_prog,
                                      uint8_t *stage, uint8_t *defs_vec,
                                      uint8_t *utable, void *render_state)
{
  const uint32_t *idx_it  = *(const uint32_t *const *)(stage + 0x40);
  const uint32_t *idx_end = *(const uint32_t *const *)(stage + 0x48);
  const uint8_t *defs_base;
  uint32_t num_buckets;
  const uint8_t *const *buckets;
  uint8_t *stacks_begin;
  uint8_t *stacks_end;
  uint32_t num_slots;

  if (idx_it == idx_end)
    return;

  defs_base    = *(const uint8_t *const *)(defs_vec + 0x08);
  num_buckets  = *(const uint32_t *)(utable + 0x8018);
  buckets      = *(const uint8_t *const *const *)(utable + 0x8010);
  stacks_begin = *(uint8_t **)(utable + 0x8388);
  stacks_end   = *(uint8_t **)(utable + 0x8390);

  if (!defs_base || num_buckets == 0 || !buckets ||
      !stacks_begin || stacks_end < stacks_begin) {
    g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
    return;
  }

  num_slots = (uint32_t)((size_t)(stacks_end - stacks_begin) / 0x90U);
#if FL_ROLE_CLIENT
  if (fl_context.process.render_fast)
    fl_validate_hints(&fl_render_hints,&g_uc_slot_cache,utable,stacks_begin,buckets,num_buckets,num_slots);
  else
    sj_uc_slot_validate_table(&g_uc_slot_cache, utable, num_slots);
#else
  sj_uc_slot_validate_table(&g_uc_slot_cache, utable, num_slots);
#endif /* FL_ROLE_CLIENT */

  for (; idx_it != idx_end; idx_it++) {
    uint32_t u_idx = *idx_it;
    const uint8_t *def = defs_base + (size_t)u_idx * 0x48U;
    uint8_t *b_begin = *(uint8_t **)(def + 0x30);
    uint8_t *b_end   = *(uint8_t **)(def + 0x38);
    int32_t type = *(const int32_t *)(def + 0x00);
    uint8_t *b;

    if (b_end <= b_begin)
      continue;

    for (b = b_begin; b < b_end; b += 0x18U) {
      uint32_t hash = *(const uint32_t *)(b + 0x00);
      uint32_t slot_idx = 0;
      const uint8_t *st;
      uint32_t depth;
      const uint8_t *top;
      uint32_t ver, prev_ver;
      const float *data;
      int32_t gl_loc;
      int force_upload;
      int32_t count;
      size_t byte_size;

#if FL_ROLE_CLIENT
      FlSlotHint *hint = NULL;
      if(fl_context.process.render_fast) {
        hint=fl_hint_for(&fl_render_hints,hash);
        if(hint->key==fl_hint_key(g_uc_slot_cache.gen,hash) &&
           hint->offset < (size_t)num_slots*0x90U) {
          st=stacks_begin+hint->offset;
          goto check_depth;
        }
      }
#endif /* FL_ROLE_CLIENT */
      if (!sj_uc_slot_lookup(&g_uc_slot_cache, hash, num_slots, &slot_idx)) {
        uint32_t bkt = hash % num_buckets;
        const uint8_t *node = buckets[bkt];
        const uint8_t *end_sentinel = buckets[num_buckets];

        while (node != NULL) {
          if (*(const uint32_t *)(node + 0x00) == hash)
            break;
          node = *(const uint8_t *const *)(node + 0x08);
        }
        if (node == NULL || node == end_sentinel) {
          g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
          return;
        }
        slot_idx = *(const uint32_t *)(node + 0x04);
        if (slot_idx >= num_slots) {
          g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
          return;
        }
        sj_uc_slot_insert(&g_uc_slot_cache, hash, slot_idx);
      }

      st = stacks_begin + (size_t)slot_idx * 0x90U;
#if FL_ROLE_CLIENT
      if(hint) {
        hint->key=fl_hint_key(g_uc_slot_cache.gen,hash);
        hint->offset=(size_t)slot_idx*0x90U;
      }
check_depth:
#endif /* FL_ROLE_CLIENT */
      depth = *(const uint32_t *)(st + 0x88);
      if (depth == 0) {
        g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
        return;
      }

      top = (st + 0x08) + ((size_t)(depth - 1U) << 4);
      ver = *(const uint32_t *)(top + 0x00);
      prev_ver = *(uint32_t *)(b + 0x10);
      if (prev_ver == ver)
        continue;

      *(uint32_t *)(b + 0x10) = ver;
      data = *(const float *const *)(top + 0x08);
      gl_loc = *(const int32_t *)(b + 0x14);
      force_upload = (prev_ver == 0U || prev_ver == 0xffffffffU);

      switch (type) {
      case 0:
      case 1:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 4U, force_upload)) {
          (*g_iat_glUniform1f)(gl_loc, data[0]);
        }
        break;

      case 2: {
        intptr_t diff = *(const uint8_t *const *)(def + 0x18) -
                        *(const uint8_t *const *)(def + 0x10);
        count = (int32_t)(diff / 24);
        if (count < 1) count = 1;
        byte_size = (size_t)count * 8U;
        if (byte_size > 64U ||
            !sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, byte_size, force_upload)) {
          (*g_iat_glUniform2fv)(gl_loc, count, data);
        }
        break;
      }

      case 3: {
        intptr_t diff = *(const uint8_t *const *)(def + 0x18) -
                        *(const uint8_t *const *)(def + 0x10);
        count = (int32_t)(diff / 24);
        if (count < 1) count = 1;
        byte_size = (size_t)count * 12U;
        if (byte_size > 64U ||
            !sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, byte_size, force_upload)) {
          (*g_iat_glUniform3fv)(gl_loc, count, data);
        }
        break;
      }

      case 4: {
        intptr_t diff = *(const uint8_t *const *)(def + 0x18) -
                        *(const uint8_t *const *)(def + 0x10);
        count = (int32_t)(diff / 24);
        if (count < 1) count = 1;
        if (hash == SJ_FASTANIM_BONES_HASH) {
          int32_t trimmed = sj_fastanim_trim_count(count, sj_get_fastanim_bone_count());
          if(trimmed<count) fl_render_count(&fl_trimmed);
#if FL_ROLE_CLIENT
          if(fl_anim_nesting) {
            fl_render_count(&fl_bone_calls);
            fl_graphics_add(&fl_bone_sent,(unsigned)trimmed);
            fl_graphics_add(&fl_bone_requested,(unsigned)count);
          }
#endif /* FL_ROLE_CLIENT */
          (*g_iat_glUniform4fv)(gl_loc, trimmed, data);
        } else {
          byte_size = (size_t)count * 16U;
          if (byte_size > 64U ||
              !sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                          gl_prog, gl_loc, (uint16_t)type,
                                          data, byte_size, force_upload)) {
            (*g_iat_glUniform4fv)(gl_loc, count, data);
          }
        }
        break;
      }

      case 5:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 4U, force_upload)) {
          (*g_iat_glUniform1fv)(gl_loc, 1, data);
        }
        break;

      case 6:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 16U, force_upload)) {
          (*g_iat_glUniform2fv)(gl_loc, 2, data);
        }
        break;

      case 7:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 36U, force_upload)) {
          (*g_iat_glUniform3fv)(gl_loc, 3, data);
        }
        break;

      case 8:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 64U, force_upload)) {
          (*g_iat_glUniform4fv)(gl_loc, 4, data);
        }
        break;

      case 10:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 16U, force_upload)) {
          (*g_iat_glUniformMatrix2fv)(gl_loc, 1, 1, data);
        }
        break;

      case 15:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 36U, force_upload)) {
          (*g_iat_glUniformMatrix3fv)(gl_loc, 1, 1, data);
        }
        break;

      case 20:
        if (!sj_uc_val_check_and_update(&g_uc_val_cache, shader, defs_base,
                                        gl_prog, gl_loc, (uint16_t)type,
                                        data, 64U, force_upload)) {
          (*g_iat_glUniformMatrix4fv)(gl_loc, 1, 0, data);
        }
        break;

      default:
        /* Restore version so original ApplyUniformList handles error path. */
        *(uint32_t *)(b + 0x10) = prev_ver;
        g_orig_apply_uniform_list(stage, defs_vec, utable, render_state);
        return;
      }
    }
  }
}

#if FL_ROLE_CLIENT
#include "../../client/src/material.inc"
static void sj_apply_uniforms_hook(void *shader, void *utable, void *render_state)
{
  fl_render_count(&fl_uniforms);
  fl_render_boundary();
#else
static void sj_apply_uniforms_hook(void *shader, void *utable, void *render_state)
{
  fl_render_count(&fl_uniforms);
#endif /* FL_ROLE_CLIENT */
  uint8_t *s = (uint8_t *)shader;
  uint8_t *rs = (uint8_t *)render_state;
  uint32_t gl_prog;

  if (!s || !utable || !rs) {
    g_orig_apply_uniforms(shader, utable, render_state);
    return;
  }

  gl_prog = *(const uint32_t *)(s + 0xec);
  if (*(uint32_t *)(rs + 0x18) != *(const uint32_t *)(rs + 0x1c)) {
    (*g_iat_glUseProgram)(gl_prog);
    *(uint32_t *)(rs + 0x18) = *(const uint32_t *)(rs + 0x1c);
  }

#if FL_ROLE_CLIENT
  if(fl_anim_nesting && fl_context.process.render_fast &&
     fl_material_stage(shader,gl_prog,s+8,s+0x60,s+0x158,utable,render_state))
      goto mx_final_shader;
  sj_apply_uniform_list_opt(shader, gl_prog, s + 0x08, s + 0x158,
                            (uint8_t *)utable, render_state);
  sj_apply_uniform_list_opt(shader, gl_prog, s + 0x60, s + 0x158,
                            (uint8_t *)utable, render_state);
mx_final_shader:
  if(mx_state.want)mx_get_material(gl_prog,shader,*(const void**)(s+0x160));
#else
  sj_apply_uniform_list_opt(shader, gl_prog, s + 0x08, s + 0x158,
                            (uint8_t *)utable, render_state);
  sj_apply_uniform_list_opt(shader, gl_prog, s + 0x60, s + 0x158,
                            (uint8_t *)utable, render_state);
#endif /* FL_ROLE_CLIENT */
}

static int sj_install_opt8_uniform_cache(int *out_bones_trim)
{
  static const uint8_t sig_apply_uniforms[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
  };
  static const uint8_t sig_apply_list[16] = {
    0x48, 0x8b, 0xc4, 0x4c, 0x89, 0x40, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x53, 0x57, 0x48, 0x81, 0xec
  };
  static const uint8_t sig_draw_anim[16] = {
    0x4c, 0x89, 0x4c, 0x24, 0x20, 0x4c, 0x89, 0x44,
    0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48
  };
  uintptr_t o_apply = 0, o_apply2 = 0, o_draw = 0;

  *out_bones_trim = 0;

  if (!sj_srv_verify_bytes(FL_RVA_APPLY_UNIFORMS, sig_apply_uniforms, sizeof(sig_apply_uniforms), "cShader::ApplyUniforms") ||
      !sj_srv_verify_bytes(FL_RVA_APPLY_LIST, sig_apply_list, sizeof(sig_apply_list), "cShader::ApplyUniformList") ||
      !sj_srv_verify_vtable_slot(FL_RVA_SHADER_VT1, 0, FL_RVA_APPLY_UNIFORMS, "cShader::ApplyUniforms_vt1")) {
    return 0;
  }

  g_iat_glUniform1f        = (gl_uniform1f_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORM1F);
  g_iat_glUniform2fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORM2FV);
  g_iat_glUniform3fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORM3FV);
  g_iat_glUniform4fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORM4FV);
  g_iat_glUniformMatrix2fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORMMATRIX2FV);
  g_iat_glUniformMatrix3fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORMMATRIX3FV);
  g_iat_glUniformMatrix4fv = (gl_uniform_mat_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORMMATRIX4FV);
  g_iat_glUniform1fv       = (gl_uniform_fv_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUNIFORM1FV);
  g_iat_glUseProgram       = (gl_use_program_fn *)(g_opt_exe_base + FL_RVA_IAT_GLUSEPROGRAM);

  if (!*g_iat_glUniform1f || !*g_iat_glUniform2fv || !*g_iat_glUniform3fv ||
      !*g_iat_glUniform4fv || !*g_iat_glUniformMatrix2fv || !*g_iat_glUniformMatrix3fv ||
      !*g_iat_glUniformMatrix4fv || !*g_iat_glUniform1fv || !*g_iat_glUseProgram) {
    if (g_opt_log)
      g_opt_log("EngineOpt skip UniformCache: unresolved GLESv2 IAT slot");
    return 0;
  }

  memset(&g_uc_val_cache, 0, sizeof(g_uc_val_cache));
  memset(&g_uc_slot_cache, 0, sizeof(g_uc_slot_cache));
  g_orig_apply_uniform_list = (apply_uniform_list_fn)(g_opt_exe_base + FL_RVA_APPLY_LIST);

  if (!sj_srv_patch_vtable_slot(FL_RVA_SHADER_VT1, 0, FL_RVA_APPLY_UNIFORMS,
                                (uintptr_t)sj_apply_uniforms_hook, &o_apply,
                                "cShader::ApplyUniforms_vt1")) {
    return 0;
  }
  g_orig_apply_uniforms = (apply_uniforms_fn)o_apply;

  /* Both shader tables share the uniform cache. Require the complete pair. */
  if (!sj_srv_patch_vtable_slot(FL_RVA_SHADER_VT2, 0, FL_RVA_APPLY_UNIFORMS,
                                (uintptr_t)sj_apply_uniforms_hook, &o_apply2,
                                "cShader::ApplyUniforms_vt2"))
    return 0;

  /* Opt 8B: DrawAnimFrame prologue detour to trim fastanim_bones vec4 upload. */
#if FL_ROLE_CLIENT
  if (!r3_selected && !(fl_context.process.compat&FL_COMPAT_TWEEN) &&
      sj_srv_verify_bytes(FL_RVA_DRAW_ANIM, sig_draw_anim, sizeof(sig_draw_anim), "DrawAnimFrame")) {
#else
  if (sj_srv_verify_bytes(FL_RVA_DRAW_ANIM, sig_draw_anim, sizeof(sig_draw_anim), "DrawAnimFrame")) {
#endif /* FL_ROLE_CLIENT */
    g_fastanim_tls_idx = TlsAlloc();
    if (g_fastanim_tls_idx != TLS_OUT_OF_INDEXES) {
      if (sj_srv_install_detour(FL_RVA_DRAW_ANIM, sig_draw_anim, sizeof(sig_draw_anim), 5,
                                (uintptr_t)sj_draw_anim_frame_hook, &o_draw,
                                "DrawAnimFrame")) {
        g_orig_draw_anim_frame = (draw_anim_frame_fn)o_draw;
        *out_bones_trim = 1;
#if FL_ROLE_CLIENT
      } else {
        TlsFree(g_fastanim_tls_idx);
        g_fastanim_tls_idx = TLS_OUT_OF_INDEXES;
#endif /* FL_ROLE_CLIENT */
      }
    }
  }

  return 1;
}

