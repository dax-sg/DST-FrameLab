/* --- Wave 2 Entity leaves (+9 -> 15) --- */
static int32_t sj_srv_dir_ent_show(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_vis))(ent, 1);
  return 0;
}

static int32_t sj_srv_dir_ent_hide(void *proxy)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_vis))(ent, 0);
  return 0;
}

static int32_t sj_srv_dir_ent_set_cansleep(void *proxy, int32_t val)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ent[0x1c6] = (val && ent[0x1cb] != 0) ? 1 : 0;
  return 0;
}

static int32_t sj_srv_dir_ent_set_clickable(void *proxy, int32_t val)
{
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ent[0x1c7] = val ? 1 : 0;
  return 0;
}

static int32_t sj_srv_dir_ent_set_aabb(void *proxy, double hw, double hh)
{
  typedef void (*fn_t)(void *, float, float);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_aabb))(ent, (float)hw, (float)hh);
  return 0;
}

static int32_t sj_srv_dir_ent_set_prefab(void *proxy, const char *s)
{
  typedef void (*fn_t)(void *, const char *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent && s) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_prefab))(ent, s);
  return 0;
}

static int32_t sj_srv_dir_ent_set_pristine(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_ent_set_pristine))(ent);
  return 0;
}

static int32_t sj_srv_dir_ent_add_tag(void *proxy, const char *s)
{
  typedef void (*hs_fn)(SjMsvcHashedString *, const char *);
  typedef void (*add_fn)(void *, const SjMsvcHashedString *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent && s) {
    SjMsvcHashedString hs;
    hs.hash = 0;
    hs.pad04 = 0;
    hs.debug_str = *(const char *const *)(g_srv_base + g_srv_rvas->direct.g_empty_debug_str);
    ((hs_fn)(g_srv_base + g_srv_rvas->direct.fn_hs_intern))(&hs, s);
    ((add_fn)(g_srv_base + g_srv_rvas->direct.fn_ent_add_tag))(ent, &hs);
  }
  return 0;
}

static int32_t sj_srv_dir_ent_remove_tag(void *proxy, uint32_t hash)
{
  typedef void (*rem_fn)(void *, const SjMsvcHashedString *);
  uint8_t *ent = sj_srv_ent_resolve(proxy);
  if (ent) {
    SjMsvcHashedString hs = { hash, 0, NULL };
    ((rem_fn)(g_srv_base + g_srv_rvas->direct.fn_ent_remove_tag))(ent, &hs);
  }
  return 0;
}

/* --- Wave 2 Transform leaves (+11 -> 16) --- */
static int32_t sj_srv_dir_tr_set_pos(void *proxy, double x, double y, double z)
{
  typedef void (*p_setpos_fn)(void *, const float[3], uint8_t);
  typedef void (*t_setpos_fn)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *phys;
  float pos[3];
  if (!comp) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  if (!isfinite(pos[0]) || !isfinite(pos[1]) || !isfinite(pos[2]))
    return -1; /* let stock log NaN/Inf warning */
  phys = *(uint8_t **)(comp + 0x28);
  if (!sj_srv_setpos_safe(comp, phys, pos[0], pos[1], pos[2]))
    return -1; /* Opt 64A: potential Lua wake/sleep callback -> deopt */
  if (phys)
    ((p_setpos_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_set_pos))(phys, pos, 1);
  else
    ((t_setpos_fn)(g_srv_base + g_srv_rvas->direct.fn_tr_set_pos))(comp, pos);
  return 0;
}

static int32_t sj_srv_dir_tr_set_rot(void *proxy, double deg)
{
  typedef void (*fn_t)(void *, float, uint8_t, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  if (!sj_srv_setrot_safe(comp))
    return -1; /* v1.1.7: platform children or enabled cPhysicsWaker -> deopt */
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_rot))(comp, (float)deg, 1, 1);
  return 0;
}

static int32_t sj_srv_dir_tr_set_scale(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float s[3];
  if (!comp || fl_transform_has_followers(*(const uint8_t *const *)(comp + 0x18)))
    return -1;
  s[0] = (float)x; s[1] = (float)y; s[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_scale))(comp, s);
  return 0;
}

static int32_t sj_srv_dir_tr_get_facing(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const int32_t *)(comp + 0x190));
  return 1;
}

static int32_t sj_srv_dir_tr_get_facing_rot(void *proxy, double *out)
{
  typedef int32_t (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_get_facingrot))(comp);
  return 1;
}

static int32_t sj_srv_dir_tr_set_facing_model(void *proxy, int32_t mode)
{
  typedef void (*fn_t)(void *, int32_t, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  /* Exact match to cTransformComponent::SetFacingModel (srv 0x08a140 / cli 0x095590):
     when is_override == 0 and mFacingModel (+0x194) == mode, it returns immediately. */
  if (*(const int32_t *)(comp + 0x194) == mode)
    return 0;
  if (!sj_srv_setrot_safe(comp))
    return -1; /* SetFacingModel calls SetRotation -> platform children / cPhysicsWaker */
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_set_facingmodel))(comp, mode, 0);
  return 0;
}
static int32_t sj_srv_dir_tr_set_nofaced(void *p)    { return sj_srv_dir_tr_set_facing_model(p, 4); }
static int32_t sj_srv_dir_tr_set_twofaced(void *p)   { return sj_srv_dir_tr_set_facing_model(p, 0); }
static int32_t sj_srv_dir_tr_set_fourfaced(void *p)  { return sj_srv_dir_tr_set_facing_model(p, 1); }
static int32_t sj_srv_dir_tr_set_sixfaced(void *p)   { return sj_srv_dir_tr_set_facing_model(p, 2); }
static int32_t sj_srv_dir_tr_set_eightfaced(void *p) { return sj_srv_dir_tr_set_facing_model(p, 3); }

static int32_t sj_srv_dir_tr_clr_hist(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_tr_clr_hist))(comp);
  return 0;
}

/* --- Wave 2 Physics leaves (+24 -> 32) --- */
static int32_t sj_srv_dir_phys_get_height(void *proxy, double *out)
{
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  out[0] = (double)(*(const float *)(comp + FL_PH_HEIGHT));
  return 1;
}

static int32_t sj_srv_dir_phys_set_mvel(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_mvel))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_phys_set_mvelovr(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_mvelovr))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_phys_clr_mvelovr(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_clr_mvelovr))(comp);
  return 0;
}

static int32_t sj_srv_dir_phys_set_vel(void *proxy, double x, double y, double z)
{
  typedef void (*fn_t)(void *, const float[3]);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  float v[3];
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  v[0] = (float)x; v[1] = (float)y; v[2] = (float)z;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_vel))(comp, v);
  return 0;
}

static int32_t sj_srv_dir_phys_stop(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_stop))(comp);
  return 0;
}

static int32_t sj_srv_dir_phys_set_damping(void *proxy, double d)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp || !sj_srv_phys_vel_safe(comp)) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_damp))(comp, (float)d);
  return 0;
}

static int32_t sj_srv_dir_phys_teleport(void *proxy, double x, double y, double z)
{
  typedef void (*setpos_fn)(void *, const float[3], uint8_t);
  typedef void (*clrh_fn)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t *tr;
  float pos[3];
  if (!comp) return -1;
  pos[0] = (float)x; pos[1] = (float)y; pos[2] = (float)z;
  if (!isfinite(pos[0]) || !isfinite(pos[1]) || !isfinite(pos[2]))
    return -1; /* Opt 64A: let stock handle NaN/Inf safely */
  tr = *(uint8_t **)(comp + FL_PH_TRANSFORM);
  if (!sj_srv_setpos_safe(tr, comp, pos[0], pos[1], pos[2]))
    return -1; /* Opt 64A */
  ((setpos_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_set_pos))(comp, pos, 1);
  ((clrh_fn)(g_srv_base + g_srv_rvas->direct.fn_phys_clr_hist))(comp);
  return 0;
}

static int32_t sj_srv_dir_phys_set_cmask1(void *proxy, int32_t m)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(comp, (uint16_t)m);
  return 0;
}

static int32_t sj_srv_dir_phys_coll_with(void *proxy, int32_t m)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(
      comp, (uint16_t)(*(const uint16_t *)(comp + FL_PH_MASK) | (uint16_t)m));
  return 0;
}

static int32_t sj_srv_dir_phys_clr_collwith(void *proxy, int32_t m)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(
      comp, (uint16_t)(*(const uint16_t *)(comp + FL_PH_MASK) & (uint16_t)(~m)));
  return 0;
}

static int32_t sj_srv_dir_phys_clr_cmask(void *proxy)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cmask))(comp, 0);
  return 0;
}

static int32_t sj_srv_dir_phys_set_cgroup(void *proxy, int32_t g)
{
  typedef void (*fn_t)(void *, uint16_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_cgroup))(comp, (uint16_t)g);
  return 0;
}

static int32_t sj_srv_dir_phys_set_mass(void *proxy, double m)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_mass))(comp, (float)m);
  return 0;
}

static int32_t sj_srv_dir_phys_set_tmass0(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_tmass0))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_phys_set_collides(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_collides))(comp, b ? 1 : 0);
  return 0;
}

static int32_t sj_srv_dir_phys_set_active(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t en = b ? 1u : 0u;
  int has_body, in_world, want_after, act;
  if (!comp) return -1;
  if (comp[FL_PH_ACTIVE] == en)
    return 0; /* Exact match to SetActive +0x04: unchanged active flag is a no-op! */
  has_body = (*(void *const *)(comp + FL_PH_BODY) != NULL);
  if (!has_body) {
    ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_active))(comp, en);
    return 0;
  }
  if (!g_srv_phys_update_active_hooked)
    return -1;
  in_world = sj_srv_phys_is_in_world_now(comp);
  /* Predict want_after without mutating comp[FL_PH_ACTIVE] permanently. */
  {
    uint8_t saved = comp[FL_PH_ACTIVE];
    comp[FL_PH_ACTIVE] = en;
    want_after = sj_srv_phys_should_be_active(comp);
    comp[FL_PH_ACTIVE] = saved;
  }
  act = sj_srv_phys_direct_action_decide(1, in_world, want_after, 1,
                                         (want_after && !in_world)
                                             ? sj_srv_phys_can_skip_wake_readonly(comp)
                                             : 0);
  if (act < 0)
    return -1;
  g_srv_phys_in_direct_bridge = 1;
  if (act == 1) g_srv_phys_suppress_wake_lua = 1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_active))(comp, en);
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  return 0;
}

static int32_t sj_srv_dir_phys_set_dontrem(void *proxy, int32_t b)
{
  typedef void (*fn_t)(void *, uint8_t);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  uint8_t en = b ? 1u : 0u;
  int has_body, in_world, want_after, act;
  if (!comp) return -1;
  has_body = (*(void *const *)(comp + FL_PH_BODY) != NULL);
  if (!has_body) {
    ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_dontrem))(comp, en);
    return 0;
  }
  if (!g_srv_phys_update_active_hooked)
    return -1;
  in_world = sj_srv_phys_is_in_world_now(comp);
  {
    uint8_t saved = comp[FL_PH_KEEP_ON_SLEEP];
    comp[FL_PH_KEEP_ON_SLEEP] = en;
    want_after = sj_srv_phys_should_be_active(comp);
    comp[FL_PH_KEEP_ON_SLEEP] = saved;
  }
  act = sj_srv_phys_direct_action_decide(1, in_world, want_after, 1,
                                         (want_after && !in_world)
                                             ? sj_srv_phys_can_skip_wake_readonly(comp)
                                             : 0);
  if (act < 0)
    return -1;
  g_srv_phys_in_direct_bridge = 1;
  if (act == 1) g_srv_phys_suppress_wake_lua = 1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_dontrem))(comp, en);
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  return 0;
}

static int32_t sj_srv_dir_phys_set_frict(void *proxy, double f)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_frict))(comp, (float)f);
  return 0;
}

static int32_t sj_srv_dir_phys_set_restit(void *proxy, double r)
{
  typedef void (*fn_t)(void *, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_restit))(comp, (float)r);
  return 0;
}

static int32_t sj_srv_dir_phys_clr_hist(void *proxy)
{
  typedef void (*fn_t)(void *);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  if (!comp) return -1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_clr_hist))(comp);
  return 0;
}

/* Opt 64A / Opt 61B: Guarded Direct-Bridge for Physics::SetSphere/SetCapsule/
   SetCylinder (cPhysicsComponent::SetShape). Transitive disassembly proof on
   both Build 768513 Win64 EXEs: UpdateActiveState (srv 0x09a040 / cli 0x0a5850)
   is the ONLY Lua-reaching callee. Prove zero Lua re-entry BEFORE calling
   SetShape and suppress notify_lua only when OnPhysicsWake is proven a no-op! */
static int32_t sj_srv_dir_phys_set_shape_guarded(void *proxy, int32_t shape_type,
                                                 double r, double h)
{
  typedef void (*fn_t)(void *, int32_t, float, float);
  uint8_t *comp = sj_srv_comp_resolve(proxy);
  const uint8_t *old_body;
  int notify_lua, want_after, act;
  if (!g_srv_phys_update_active_hooked || !fl_shape_eligible(comp, shape_type, r, h))
    return -1;
  old_body = *(const uint8_t *const *)(comp + FL_PH_BODY);
  /* Exact match to SetShape (+0x163..+0x181):
     notify_lua = (old_body == NULL || old_body->m_broadphaseHandle != NULL). */
  notify_lua = (!old_body || *(void *const *)(old_body + 0xc8) != NULL) ? 1 : 0;
  want_after = sj_srv_phys_should_be_active(comp);
  /* Newly created btRigidBody has m_broadphaseHandle == NULL (in_world == 0). */
  act = sj_srv_phys_direct_action_decide(1, 0, want_after, notify_lua,
                                         (want_after && notify_lua)
                                             ? sj_srv_phys_can_skip_wake_readonly(comp)
                                             : 0);
  if (act < 0)
    return -1;
  g_srv_phys_in_direct_bridge = 1;
  if (act == 1) g_srv_phys_suppress_wake_lua = 1;
  ((fn_t)(g_srv_base + g_srv_rvas->direct.fn_phys_set_shape))(
      comp, shape_type, (float)r, (float)h);
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  return 0;
}

static int32_t sj_srv_dir_phys_set_sphere(void *proxy, double r)
{
  return sj_srv_dir_phys_set_shape_guarded(proxy, 2, r, 0.0);
}

static int32_t sj_srv_dir_phys_set_capsule(void *proxy, double r, double h)
{
  return sj_srv_dir_phys_set_shape_guarded(proxy, 1, r, h);
}

static int32_t sj_srv_dir_phys_set_cylinder(void *proxy, double r, double h)
{
  return sj_srv_dir_phys_set_shape_guarded(proxy, 3, r, h);
}

