/* =========================================================================
** Opt 15: cEntityManager::Update & WallUpdate O(1) Noop Pool Skip
** ========================================================================= */

static void sj_srv_em_update_fast(void *em_ptr, float dt)
{
  typedef void (*batch_fn_t)(float);
  typedef void (*comp_upd_fn_t)(void *, float);
  typedef void (*flush_fn_t)(void *);
  uint8_t *em = (uint8_t *)em_ptr;
  const uint8_t *sim = *(const uint8_t *const *)(em + 0x10);
  const uint8_t *st = sim ? *(const uint8_t *const *)(sim + 0xb8) : NULL;
  uint32_t mode = st ? *(const uint32_t *)(st + 0x20) : 0u;
  void *noop_fn = (void *)(g_srv_base + g_srv_rvas->core.comp_postupdate_noop);

  if (mode != 1u && mode != 2u) {
    uint8_t **lb = *(uint8_t ***)(em + 0x40);
    uint8_t **le = *(uint8_t ***)(em + 0x48);
    em[FL_EM_SLEEP] = 0;
    for (; lb < le; lb++) {
      uint8_t *list = *lb;
      if (list[0x50] != 0u) {
        batch_fn_t bfn = *(batch_fn_t *)(list + 0x48);
        if (bfn) {
          bfn(dt);
        } else {
          void **cb = *(void ***)(list + 0x30);
          void **ce = *(void ***)(list + 0x38);
          if (cb < ce) {
            void *fn = (*(void *const *const *)(*cb))[1]; /* +0x08 */
            if (fn != noop_fn) {
              for (; cb < ce; cb++) {
                void *c = *cb;
                ((comp_upd_fn_t)((*(void *const *const *)c)[1]))(c, dt);
              }
            }
          }
        }
      } else {
        void **cb = *(void ***)(list + 0x10);
        void **ce = *(void ***)(list + 0x18);
        if (cb < ce) {
          void *fn = (*(void *const *const *)(*cb))[1];
          if (fn != noop_fn) {
            for (; cb < ce; cb++) {
              void *c = *cb;
              ((comp_upd_fn_t)((*(void *const *const *)c)[1]))(c, dt);
            }
          }
        }
      }
    }
    em[FL_EM_SLEEP] = 1;
  }
  ((flush_fn_t)(g_srv_base + g_srv_rvas->core.em_flush_pending))(em);
}

static void sj_srv_em_wallupdate_fast(void *em_ptr, float dt)
{
  typedef void (*comp_wupd_fn_t)(void *, float);
  uint8_t *em = (uint8_t *)em_ptr;
  const uint8_t *sim = *(const uint8_t *const *)(em + 0x10);
  const uint8_t *st = sim ? *(const uint8_t *const *)(sim + 0xb8) : NULL;
  uint32_t mode = st ? *(const uint32_t *)(st + 0x20) : 0u;
  void *noop_fn = (void *)(g_srv_base + g_srv_rvas->core.comp_postupdate_noop);

  if (mode != 1u && mode != 2u) {
    uint8_t **lb = *(uint8_t ***)(em + 0x60);
    uint8_t **le = *(uint8_t ***)(em + 0x68);
    for (; lb < le; lb++) {
      uint8_t *list = *lb;
      void **cb = list[0x50] ? *(void ***)(list + 0x30) : *(void ***)(list + 0x10);
      void **ce = list[0x50] ? *(void ***)(list + 0x38) : *(void ***)(list + 0x18);
      if (cb < ce) {
        void *fn = (*(void *const *const *)(*cb))[2]; /* +0x10 */
        if (fn != noop_fn) {
          for (; cb < ce; cb++) {
            void *c = *cb;
            ((comp_wupd_fn_t)((*(void *const *const *)c)[2]))(c, dt);
          }
        }
      }
    }
  } else {
    uint8_t **lb = *(uint8_t ***)(em + 0xc0);
    uint8_t **le = *(uint8_t ***)(em + 0xc8);
    em[FL_EM_SLEEP] = 0;
    for (; lb < le; lb++) {
      uint8_t *list = *lb;
      void **cb = list[0x50] ? *(void ***)(list + 0x30) : *(void ***)(list + 0x10);
      void **ce = list[0x50] ? *(void ***)(list + 0x38) : *(void ***)(list + 0x18);
      if (cb < ce) {
        void *fn = (*(void *const *const *)(*cb))[5]; /* +0x28 */
        if (fn != noop_fn) {
          for (; cb < ce; cb++) {
            void *c = *cb;
            ((comp_wupd_fn_t)((*(void *const *const *)c)[5]))(c, dt);
          }
        }
      }
    }
    em[FL_EM_SLEEP] = 1;
  }
}

static int sj_srv_install_opt15_em_updates(int *out_upd, int *out_wupd)
{
  static const uint8_t sig_upd[16] = {
    0x40, 0x55, 0x48, 0x83, 0xec, 0x50, 0x48, 0x8b,
    0xe9, 0x4c, 0x8d, 0x05, 0x00, 0x00, 0x00, 0x00
  };
  static const uint8_t mask_upd[16] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00
  };
  static const uint8_t sig_wupd[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
  };
  static const uint8_t sig_flush[8] = {
    0x40, 0x56, 0x48, 0x83, 0xec, 0x50, 0x48, 0x8b
  };
  int ok_u = 0, ok_w = 0;

  if (sj_srv_verify_bytes(g_srv_rvas->core.em_flush_pending, sig_flush, 8, "cEM::FlushPending") &&
      sj_srv_install_detour_masked(g_srv_rvas->core.em_update, sig_upd, mask_upd,
                                   sizeof(sig_upd), 9,
                                   (uintptr_t)sj_srv_em_update_fast, NULL,
                                   "cEntityManager::Update")) {
    ok_u = 1;
  }
  if (sj_srv_install_detour(g_srv_rvas->core.em_wallupdate, sig_wupd, sizeof(sig_wupd), 10,
                            (uintptr_t)sj_srv_em_wallupdate_fast, NULL,
                            "cEntityManager::WallUpdate")) {
    ok_w = 1;
  }
  *out_upd = ok_u;
  *out_wupd = ok_w;
  return (ok_u || ok_w);
}

