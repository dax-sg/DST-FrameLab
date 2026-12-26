/* =========================================================================
** Opt 18: Bullet Integration & Activation Fast (bt-integ-fast, MSVC x64)
**   - Fused btDiscreteDynamicsWorld::integrateTransforms (0x376740)
**   - btRigidBody::updateInertiaTensor identity-basis fast path (0x374720)
**   - Fused btDiscreteDynamicsWorld::updateActivationState (0x376500)
** ========================================================================= */

SJ_SRV_API int sj_srv_bt_integrate_body_zero_angvel(uint8_t *body, float dt,
                                                    int use_ccd)
{
  uint32_t wx, wy, wz;
  float nx, ny, nz;

  /* Require non-static/non-kinematic (m_collisionFlags +0xe8). */
  if ((*(const uint32_t *)(body + 0xe8) & 3u) != 0u)
    return 0;

  /* Require CCD inactive on this body (m_ccdMotionThreshold +0x120). */
  if (use_ccd) {
    float ccd = *(const float *)(body + 0x120);
    if ((ccd * ccd) != 0.0f)
      return 0;
  }

  /* Check m_angularVelocity (+0x170..+0x178) == (0, 0, 0) (both +0.0f and -0.0f). */
  memcpy(&wx, body + 0x170, 4);
  memcpy(&wy, body + 0x174, 4);
  memcpy(&wz, body + 0x178, 4);
  if (((wx | wy | wz) & 0x7fffffffu) != 0u)
    return 0;

  /* Predicted origin: m_worldTransform.origin (+0x40) + m_linearVelocity (+0x160) * dt. */
  nx = *(const float *)(body + 0x40) + *(const float *)(body + 0x160) * dt;
  ny = *(const float *)(body + 0x44) + *(const float *)(body + 0x164) * dt;
  nz = *(const float *)(body + 0x48) + *(const float *)(body + 0x168) * dt;

  /* Inlined proceedToTransform (0x375390 -> 0x374da0 for non-kinematic):
     1. m_interpolationWorldTransform (+0x50..+0x8f) = newTransform
     2. m_interpolationLinearVelocity (+0x90) = m_linearVelocity (+0x160)
     3. m_interpolationAngularVelocity (+0xa0) = m_angularVelocity (+0x170)
     4. m_worldTransform.origin (+0x40..+0x4f) = newOrigin (basis unchanged -> skip updateInertiaTensor!) */
  memcpy(body + 0x50, body + 0x10, 48u);
  *(float *)(body + 0x80) = nx;
  *(float *)(body + 0x84) = ny;
  *(float *)(body + 0x88) = nz;
  *(uint32_t *)(body + 0x8c) = 0u;
  memcpy(body + 0x90, body + 0x160, 16u);
  memcpy(body + 0xa0, body + 0x170, 16u);
  *(float *)(body + 0x40) = nx;
  *(float *)(body + 0x44) = ny;
  *(float *)(body + 0x48) = nz;
  *(uint32_t *)(body + 0x4c) = 0u;
  return 1;
}

SJ_SRV_API int sj_srv_bt_update_inertia_tensor_fast(uint8_t *body)
{
  uint32_t b00, b01, b02, b10, b11, b12, b20, b21, b22;
  float ix, iy, iz;

  /* m_worldTransform.basis rows at +0x10, +0x20, +0x30 (MSVC x64). */
  memcpy(&b00, body + 0x10, 4);
  memcpy(&b01, body + 0x14, 4);
  memcpy(&b02, body + 0x18, 4);
  memcpy(&b10, body + 0x20, 4);
  memcpy(&b11, body + 0x24, 4);
  memcpy(&b12, body + 0x28, 4);
  memcpy(&b20, body + 0x30, 4);
  memcpy(&b21, body + 0x34, 4);
  memcpy(&b22, body + 0x38, 4);

  if (b00 != 0x3f800000u || b11 != 0x3f800000u || b22 != 0x3f800000u)
    return 0;
  if (((b01 | b02 | b10 | b12 | b20 | b21) & 0x7fffffffu) != 0u)
    return 0;

  /* m_invInertiaLocal at +0x1c0..+0x1c8 (MSVC x64). */
  ix = *(const float *)(body + 0x1c0);
  iy = *(const float *)(body + 0x1c4);
  iz = *(const float *)(body + 0x1c8);
  if (!(fabsf(ix) <= FLT_MAX && fabsf(iy) <= FLT_MAX && fabsf(iz) <= FLT_MAX))
    return 0;

  /* m_invInertiaTensorWorld at +0x130..+0x15f (diagonal +0x130, +0x144, +0x158). */
  memset(body + 0x130, 0, 48u);
  *(float *)(body + 0x130) = ix;
  *(float *)(body + 0x144) = iy;
  *(float *)(body + 0x158) = iz;
  return 1;
}

static inline void sj_srv_bt_set_act_state_inline(uint8_t *body, int32_t new_state)
{
  int32_t cur = *(const int32_t *)(body + 0xf4);
  if ((uint32_t)(cur - 4) > 1u)
    *(int32_t *)(body + 0xf4) = new_state;
}

SJ_SRV_API void sj_srv_bt_update_activation_body(uint8_t *body, float dt,
                                                 uint8_t disable_deact,
                                                 float deact_time)
{
  int32_t state = *(const int32_t *)(body + 0xf4);

  if (((uint32_t)(state - 2) & ~2u) != 0u) {
    float vx = *(const float *)(body + 0x160);
    float vy = *(const float *)(body + 0x164);
    float vz = *(const float *)(body + 0x168);
    float lt = *(const float *)(body + 0x20c);
    float lv2 = vx * vx + vy * vy + vz * vz;
    if (lt * lt > lv2) {
      float wx = *(const float *)(body + 0x170);
      float wy = *(const float *)(body + 0x174);
      float wz = *(const float *)(body + 0x178);
      float at = *(const float *)(body + 0x210);
      float av2 = wx * wx + wy * wy + wz * wz;
      if (at * at > av2) {
        *(float *)(body + 0xf8) += dt;
      } else {
        *(float *)(body + 0xf8) = 0.0f;
        sj_srv_bt_set_act_state_inline(body, 0);
        state = *(const int32_t *)(body + 0xf4);
      }
    } else {
      *(float *)(body + 0xf8) = 0.0f;
      sj_srv_bt_set_act_state_inline(body, 0);
      state = *(const int32_t *)(body + 0xf4);
    }
  }

  if (state == 4)
    return;

  if (!disable_deact && !(deact_time == 0.0f)) {
    if ((uint32_t)(state - 2) <= 1u || *(const float *)(body + 0xf8) > deact_time) {
      if ((*(const uint32_t *)(body + 0xe8) & 3u) != 0u) {
        sj_srv_bt_set_act_state_inline(body, 2);
      } else if (state == 1) {
        sj_srv_bt_set_act_state_inline(body, 3);
      } else if (*(const int32_t *)(body + 0xf4) == 2) {
        *(int32_t *)(body + 0x128) += 2;
        memset(body + 0x160, 0, 32u);
      }
      return;
    }
  }
  sj_srv_bt_set_act_state_inline(body, 1);
}

typedef void (*srv_bt_integ_tr_fn)(void *world, float dt);
typedef void (*srv_bt_upd_inert_fn)(void *body);
typedef void (*srv_bt_upd_act_fn)(void *world, float dt);
typedef void (*srv_bt_proceed_fn)(void *body, const uint8_t *tr);

static srv_bt_integ_tr_fn  g_srv_orig_bt_integ_tr   = NULL;
static srv_bt_upd_inert_fn g_srv_orig_bt_upd_inert  = NULL;
static srv_bt_upd_act_fn   g_srv_orig_bt_upd_act    = NULL;

static void sj_srv_bt_integrate_transforms_hook(void *world_ptr, float dt)
{
  uint8_t *w = (uint8_t *)world_ptr;
  int32_t n = *(const int32_t *)(w + 0x144);
  uint8_t **bodies;
  int32_t i;
  int use_ccd;

  if (n <= 0)
    return;
  if (w[0x17b] != 0u && *(const int32_t *)(w + 0x1ac) > 0) {
    g_srv_orig_bt_integ_tr(world_ptr, dt);
    return;
  }

  bodies = *(uint8_t ***)(w + 0x150);
  use_ccd = (w[0x40] != 0u) ? 1 : 0;

  for (i = 0; i < n; i++) {
    uint8_t *body = bodies[i];
    int32_t act;
    if (i + 2 < n)
      __builtin_prefetch(bodies[i + 2], 1, 1);
    *(float *)(body + 0x118) = 1.0f; /* m_hitFraction = 1.0f */
    act = *(const int32_t *)(body + 0xf4);
    if (act == 5 || act == 2 || ((*(const uint32_t *)(body + 0xe8)) & 3u) != 0u)
      continue;
    if (sj_srv_bt_integrate_body_zero_angvel(body, dt, use_ccd))
      continue;
    {
      uint8_t pred_tr[64];
      if (g_srv_orig_bt_pred_integ)
        g_srv_orig_bt_pred_integ(body, dt, pred_tr);
      else
        ((srv_bt_pred_integ_fn)(g_srv_base + g_srv_rvas->bullet.predict_integrated))(body, dt, pred_tr);
      ((srv_bt_proceed_fn)(g_srv_base + g_srv_rvas->bullet.proceed_to_tr))(body, pred_tr);
    }
  }
}

static void sj_srv_bt_update_inertia_hook(void *body_ptr)
{
  if (sj_srv_bt_update_inertia_tensor_fast((uint8_t *)body_ptr))
    return;
  g_srv_orig_bt_upd_inert(body_ptr);
}

static void sj_srv_bt_update_activation_hook(void *world_ptr, float dt)
{
  uint8_t *w = (uint8_t *)world_ptr;
  int32_t n = *(const int32_t *)(w + 0x144);
  uint8_t **bodies;
  uint8_t disable_deact;
  float deact_time;
  int32_t i;

  if (n <= 0)
    return;
  bodies = *(uint8_t ***)(w + 0x150);
  disable_deact = *(const uint8_t *)(g_srv_base + g_srv_rvas->bullet.disable_deact_b);
  deact_time = *(const float *)(g_srv_base + g_srv_rvas->bullet.deact_time_f32);

  for (i = 0; i < n; i++) {
    uint8_t *body = bodies[i];
    if (i + 2 < n)
      __builtin_prefetch(bodies[i + 2], 1, 1);
    if (!body)
      continue;
    sj_srv_bt_update_activation_body(body, dt, disable_deact, deact_time);
  }
}

static int sj_srv_install_opt18_bt_integ_fast(void)
{
  static const uint8_t sig_integ[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57
  };
  static const uint8_t sig_proceed[5] = {
    0xe9, 0x0b, 0xfa, 0xff, 0xff
  };
  static const uint8_t sig_inert[16] = {
    0x48, 0x8b, 0xc4, 0x48, 0x81, 0xec, 0xd8, 0x00,
    0x00, 0x00, 0x0f, 0x29, 0x70, 0xe8, 0x0f, 0x29
  };
  static const uint8_t sig_act[16] = {
    0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x7c,
    0x24, 0x20, 0x41, 0x54, 0x48, 0x83, 0xec, 0x60
  };
  uintptr_t orig = 0;
  int n = 0;

  if (sj_srv_verify_bytes(g_srv_rvas->bullet.proceed_to_tr, sig_proceed, sizeof(sig_proceed),
                          "btRigidBody::proceedToTransform") &&
      sj_srv_install_detour(g_srv_rvas->bullet.integ_transforms, sig_integ, sizeof(sig_integ), 11,
                            (uintptr_t)sj_srv_bt_integrate_transforms_hook, &orig,
                            "btDDW::integrateTransforms")) {
    g_srv_orig_bt_integ_tr = (srv_bt_integ_tr_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.update_inertia, sig_inert, sizeof(sig_inert), 10,
                            (uintptr_t)sj_srv_bt_update_inertia_hook, &orig,
                            "btRigidBody::updateInertiaTensor")) {
    g_srv_orig_bt_upd_inert = (srv_bt_upd_inert_fn)orig;
    n++;
  }
  orig = 0;
  if (sj_srv_install_detour(g_srv_rvas->bullet.update_act_state, sig_act, sizeof(sig_act), 10,
                            (uintptr_t)sj_srv_bt_update_activation_hook, &orig,
                            "btDDW::updateActivationState")) {
    g_srv_orig_bt_upd_act = (srv_bt_upd_act_fn)orig;
    n++;
  }
  return n;
}

