#if FL_ABI_ORIGINAL
/* =========================================================================
** Opt 19: Physics SetShape & Compound Inertia Fast (phys-setshape-fast)
**   - 19A: cPhysicsComponent::SetShape (0x09bc0b) 39B duplicate inertia /
**          setMassProps / updateInertiaTensor elimination (inline CF_STATIC_OBJECT)
**   - 19B: btCompoundShape::calculateLocalInertia (vtable slot 7) cached
**          m_localAabbMin (+0x40), m_localAabbMax (+0x50), m_collisionMargin (+0x6c)
** ========================================================================= */
#else
/* =========================================================================
** Opt 19: Physics SetShape & Compound Inertia Fast (phys-setshape-fast)
**   - 19A: cPhysicsComponent::SetShape 46B duplicate inertia /
**          setMassProps / updateInertiaTensor elimination (inline CF_STATIC_OBJECT)
**   - 19B: btCompoundShape::calculateLocalInertia (vtable slot 7) cached
**          m_localAabbMin (+0x40), m_localAabbMax (+0x50), m_collisionMargin (+0x6c)
** ========================================================================= */
#endif

#ifdef FL_UNIT
SJ_SRV_API uint32_t sj_srv_phys_setshape_fix_flags(uint32_t cur_flags, float mass)
{
  uint32_t flags = cur_flags & ~1u;
  if (mass == 0.0f)
    flags |= 1u;
  return flags;
}
#endif

SJ_SRV_API void sj_srv_bt_compound_calc_inertia(const float local_aabb_min[3],
                                                const float local_aabb_max[3],
                                                float margin, float mass,
                                                float out_inertia[3])
{
  float hx = (local_aabb_max[0] - local_aabb_min[0]) * 0.5f + margin;
  float hy = (local_aabb_max[1] - local_aabb_min[1]) * 0.5f + margin;
  float hz = (local_aabb_max[2] - local_aabb_min[2]) * 0.5f + margin;
  float cx = (local_aabb_max[0] + local_aabb_min[0]) * 0.5f;
  float cy = (local_aabb_max[1] + local_aabb_min[1]) * 0.5f;
  float cz = (local_aabb_max[2] + local_aabb_min[2]) * 0.5f;
  float ax_min = cx - hx, ax_max = cx + hx;
  float ay_min = cy - hy, ay_max = cy + hy;
  float az_min = cz - hz, az_max = cz + hz;
  float lx = (ax_max - ax_min) * 0.5f;
  float ly = (ay_max - ay_min) * 0.5f;
  float lz = (az_max - az_min) * 0.5f;
  float m12 = mass / 12.0f;
  float lx2, ly2, lz2;

  lx = lx + lx;
  ly = ly + ly;
  lz = lz + lz;
  lx2 = lx * lx;
  ly2 = ly * ly;
  lz2 = lz * lz;
  out_inertia[0] = m12 * (ly2 + lz2);
  out_inertia[1] = m12 * (lx2 + lz2);
  out_inertia[2] = m12 * (lx2 + ly2);
}

typedef void (*srv_bt_comp_calc_iner_fn)(const void *shape, float mass, float *out_inertia);
static srv_bt_comp_calc_iner_fn g_srv_orig_bt_comp_calc_iner = NULL;

static void sj_srv_bt_compound_calc_inertia_hook(const void *shape, float mass,
                                                 float *out_inertia)
{
  const uint8_t *s = (const uint8_t *)shape;
  const uintptr_t *vt = *(const uintptr_t *const *)s;
  int32_t n_children = *(const int32_t *)(s + 0x1c);

  if (n_children > 0 &&
      vt[1] == (g_srv_base + g_srv_rvas->bullet.comp_get_aabb) &&
      vt[11] == (g_srv_base + g_srv_rvas->bullet.comp_get_margin)) {
    sj_srv_bt_compound_calc_inertia((const float *)(s + 0x40),
                                    (const float *)(s + 0x50),
                                    *(const float *)(s + 0x6c),
                                    mass, out_inertia);
    return;
  }
  g_srv_orig_bt_comp_calc_iner(shape, mass, out_inertia);
}

static int sj_srv_install_opt19_phys_setshape_fast(void)
{
#if FL_ABI_ORIGINAL
  static const uint8_t exp_dup_tmpl[39] = {
    0x48, 0x8b, 0x8b, 0x88, 0x00, 0x00, 0x00, /* mov rcx, [rbx+0x88] */
    0x48, 0x8b, 0x01,                         /* mov rax, [rcx] */
    0xff, 0x50, 0x38,                         /* call [rax+0x38] */
    0x48, 0x8b, 0x4b, 0x78,                   /* mov rcx, [rbx+0x78] */
    0x4c, 0x8d, 0x44, 0x24, 0x20,             /* lea r8, [rsp+0x20] */
    0x0f, 0x28, 0xcf,                         /* movaps xmm1, xmm7 */
    0xe8, 0x00, 0x00, 0x00, 0x00,             /* call btRigidBody::setMassProps (computed) */
    0x48, 0x8b, 0x4b, 0x78,                   /* mov rcx, [rbx+0x78] */
    0xe8, 0x00, 0x00, 0x00, 0x00              /* call btRigidBody::updateInertiaTensor (computed) */
#else
  /* Both 768513 targets carry the mass in xmm9, the shape at +0xc8
     and the rigid body at +0xb8. Validate the complete sequence, including
     both function destinations, before selecting this optimization. */
  static const uint8_t exp_dup_tmpl[46] = {
    0x48,0x8b,0x8b,0xc8,0x00,0x00,0x00, 0x48,0x8b,0x01, 0xff,0x50,0x38,
    0x48,0x8b,0x8b,0xb8,0x00,0x00,0x00, 0x4c,0x8d,0x44,0x24,0x20,
    0x41,0x0f,0x28,0xc9, 0xe8,0,0,0,0,
    0x48,0x8b,0x8b,0xb8,0x00,0x00,0x00, 0xe8,0,0,0,0
#endif
  };
#if FL_ABI_ORIGINAL
  uint8_t exp_dup[39];
#else
  uint8_t exp_dup[sizeof(exp_dup_tmpl)];
#endif
  int32_t rel_mass, rel_upd_iner;
#if FL_ABI_ORIGINAL
  static const uint8_t patch_dup[39] = {
    0x48, 0x8b, 0x4b, 0x78,                   /* mov rcx, [rbx+0x78] */
    0x8b, 0x81, 0xe8, 0x00, 0x00, 0x00,       /* mov eax, [rcx+0xe8] */
    0x83, 0xe0, 0xfe,                         /* and eax, -2 */
    0x66, 0x0f, 0xef, 0xc0,                   /* pxor xmm0, xmm0 */
    0x0f, 0x2e, 0xf8,                         /* ucomiss xmm7, xmm0 */
    0x7a, 0x05,                               /* jp +5 (NaN -> clear bit 0) */
    0x75, 0x03,                               /* jne +3 */
    0x83, 0xc8, 0x01,                         /* or eax, 1 */
    0x89, 0x81, 0xe8, 0x00, 0x00, 0x00,       /* mov [rcx+0xe8], eax */
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90        /* 6 NOPs */
#else
  static const uint8_t patch_dup[46] = {
    0x48,0x8b,0x8b,0xb8,0x00,0x00,0x00,      /* rcx = component->body */
    0x8b,0x81,0xe8,0x00,0x00,0x00, 0x83,0xe0,0xfe,
    0x66,0x0f,0xef,0xc0, 0x44,0x0f,0x2e,0xc8, /* compare xmm9 to zero */
    0x7a,0x05, 0x75,0x03, 0x83,0xc8,0x01,   /* unordered or nonzero stays dynamic */
    0x89,0x81,0xe8,0x00,0x00,0x00,
    0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90
#endif
  };
  uintptr_t orig = 0;
  int n = 0;

  /* Both rel32 destinations matter when replacing the entire sequence. */
  memcpy(exp_dup, exp_dup_tmpl, sizeof(exp_dup));
  rel_mass = (int32_t)((intptr_t)g_srv_rvas->bullet.set_mass_props -
#if FL_ABI_ORIGINAL
                       (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 30));
  memcpy(exp_dup + 26, &rel_mass, 4);
#else
                       (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 34));
  memcpy(exp_dup + 30, &rel_mass, 4);
#endif
  rel_upd_iner = (int32_t)((intptr_t)g_srv_rvas->bullet.update_inertia -
#if FL_ABI_ORIGINAL
                           (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 39));
  memcpy(exp_dup + 35, &rel_upd_iner, 4);
#else
                           (intptr_t)(g_srv_rvas->bullet.phys_setshape_dup + 46));
  memcpy(exp_dup + 42, &rel_upd_iner, 4);
#endif

  if (sj_srv_patch_bytes(g_srv_rvas->bullet.phys_setshape_dup, exp_dup,
                                sizeof(exp_dup), 0, patch_dup, sizeof(patch_dup),
                                "cPhysics::SetShape_dup"))
    n++;

  if (sj_srv_verify_vtable_slot(g_srv_rvas->bullet.comp_shape_vtbl, 1,
                                g_srv_rvas->bullet.comp_get_aabb, "btCompound::getAabb") &&
      sj_srv_verify_vtable_slot(g_srv_rvas->bullet.comp_shape_vtbl, 11,
                                g_srv_rvas->bullet.comp_get_margin, "btCompound::getMargin") &&
      sj_srv_patch_vtable_slot(g_srv_rvas->bullet.comp_shape_vtbl, 7,
                               g_srv_rvas->bullet.comp_calc_iner,
                               (uintptr_t)sj_srv_bt_compound_calc_inertia_hook,
                               &orig, "btCompound::calcLocalInertia")) {
    g_srv_orig_bt_comp_calc_iner = (srv_bt_comp_calc_iner_fn)orig;
    n++;
  }
  return n;
}

