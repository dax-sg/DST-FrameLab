static int sj_srv_verify_direct_bridge(void)
{
  static const uint8_t sig_tr_upd[8]   = {0x4c, 0x8b, 0xdc, 0x49, 0x89, 0x5b, 0x08, 0x49};
#if FL_ABI_ORIGINAL
  static const uint8_t sig_p_vel[8]    = {0x4c, 0x8b, 0x41, 0x78, 0x4d, 0x85, 0xc0, 0x75};
  static const uint8_t sig_p_mspd[8]   = {0xf3, 0x0f, 0x10, 0x49, 0x58, 0xf3, 0x0f, 0x10};
#else
  static const uint8_t sig_p_vel[8]    = {0x4c, 0x8b, 0x81, 0xb8, 0x00, 0x00, 0x00, 0x4d};
  static const uint8_t sig_p_mspd[8]   = {0xf3, 0x0f, 0x10, 0x89, 0x98, 0x00, 0x00, 0x00};
#endif
  static const uint8_t sig_a_done[8]   = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_a_len[8]    = {0x48, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0x48};
  static const uint8_t sig_a_time[8]   = {0x83, 0xb9, 0x90, 0x00, 0x00, 0x00, 0x01, 0x75};
  static const uint8_t sig_a_nfr[8]    = {0x48, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0x48};
  static const uint8_t sig_a_fr[8]     = {0x48, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0x4c};
  static const uint8_t sig_a_dt[8]     = {0xf3, 0x0f, 0x10, 0x41, 0x2c, 0x0f, 0x2e, 0xc1};
  static const uint8_t sig_a_rt[8]     = {0x38, 0x91, 0x98, 0x00, 0x00, 0x00, 0x74, 0x10};
  static const uint8_t sig_m_tile[8]   = {0x48, 0x8b, 0x81, 0xa0, 0x01, 0x00, 0x00, 0xf3};
  static const uint8_t sig_m_vg[8]     = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c};
  static const uint8_t sig_tr_sp[8]    = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_p_sp[8]     = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48};
#if FL_ABI_ORIGINAL
  static const uint8_t sig_p_mv[8]     = {0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0x41, 0x28};
#else
  static const uint8_t sig_p_mv[8]     = {0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0x41, 0x68};
#endif
  static const uint8_t sig_a_pl[8]     = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8b};
  static const uint8_t sig_nv_md[7]    = {0xc6, 0x41, 0x08, 0x0b, 0x48, 0x8b, 0x15};
  static const uint8_t sig_m_txy[8]    = {0x85, 0xd2, 0x78, 0x2b, 0x4c, 0x8b, 0x89, 0xa0};
  static const uint8_t sig_tr_plat[8]  = {0x88, 0x91, 0x9c, 0x01, 0x00, 0x00, 0xc3, 0xcc};
  static const uint8_t sig_a_shd[16]   = {
    0xf3, 0x0f, 0x10, 0x05, 0x00, 0x00, 0x00, 0x00,
    0x0f, 0x57, 0xd2, 0x48, 0x8d, 0x44, 0x24, 0x10
  };
  static const uint8_t mask_a_shd[16]  = {
    0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
  };
  static const uint8_t sig_a_ero[8]    = {0x4c, 0x8b, 0x81, 0xf0, 0x00, 0x00, 0x00, 0xf3};
  static const uint8_t sig_a_hat[8]    = {0x48, 0x8b, 0x89, 0xf0, 0x00, 0x00, 0x00, 0xe9};
  static const uint8_t sig_s_pl1[8]    = {0x4c, 0x8b, 0xdc, 0x55, 0x41, 0x54, 0x41, 0x56};
  static const uint8_t sig_s_pl2[8]    = {0x4c, 0x8b, 0xdc, 0x55, 0x41, 0x54, 0x41, 0x55};
  static const uint8_t sig_hs_ct[8]    = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_s_prm[8]    = {0x40, 0x55, 0x41, 0x54, 0x41, 0x55, 0x48, 0x83};
  static const uint8_t sig_a_csb[8]    = {0x48, 0x83, 0xec, 0x48, 0x48, 0x83, 0xb9, 0x50};
#if FL_ABI_ORIGINAL
  static const uint8_t sig_e_ret[8]    = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83};
#else
  static const uint8_t sig_e_ret[8]    = {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55, 0x56, 0x57};
#endif
  static const uint8_t sig_nm_ge[8]    = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b};
  static const uint8_t sig_em_ce[8]    = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74};
  static const uint8_t sig_k_alc[8]    = {0x48, 0x83, 0xec, 0x48, 0x33, 0xc0, 0x48, 0x8b};
  static const uint8_t sig_ep_ct[8]    = {0x48, 0x89, 0x11, 0x4c, 0x8b, 0x82, 0xf0, 0x00};
  static const uint8_t sig_m_tc3[8]    = {0x48, 0x83, 0xec, 0x18, 0x48, 0x8b, 0x81, 0xa0};
  static const uint8_t sig_m_tvis[8]   = {0x48, 0x83, 0xec, 0x48, 0x4c, 0x8b, 0x89, 0xa8};
  static const uint8_t sig_pf_p2c[8]   = {0x48, 0x8b, 0x41, 0x20, 0xf3, 0x0f, 0x10, 0x25};
  static const uint8_t sig_pf_hop[8]   = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x4c, 0x8b, 0x89};
  static const uint8_t sig_pf_addw_srv[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83};
  static const uint8_t sig_pf_addw_cli[8] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c};
  const uint8_t *sig_pf_addw = g_srv_rvas->is_client ? sig_pf_addw_cli : sig_pf_addw_srv;
  static const uint8_t sig_pf_remw[8]  = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c};
  static const uint8_t sig_e_cpred[8]  = {0x40, 0x53, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b};
  static const uint8_t sig_e_onsp[8]   = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x56, 0x48, 0x83};
  static const uint8_t sig_em_getg[8]  = {0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83};
  static const uint8_t sig_sim_lua[] = {0x40,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0x30,0x01,0x00,0x00};
  static const uint8_t sig_nm_ref[8]   = {0x48, 0x85, 0xd2, 0x74, 0x13, 0x48, 0x8b, 0x89};
  static const uint8_t sig_m_tco[8]    = {0x4c, 0x8b, 0x89, 0xa0, 0x01, 0x00, 0x00, 0xf3};
  static const uint8_t sig_m_txy7[8]   = {0x48, 0x8b, 0x81, 0xa0, 0x01, 0x00, 0x00, 0xf3};
  /* Exact 14B prologue of cFollowerComponent::SetOffset (srv 0x0aa180 / cli 0x0b57f0),
     including movss xmm1, [rdx] (f3 0f 10 0a) proving const float v[3] pointer ABI. */
  static const uint8_t sig_fol_off[14] = {
    0x83, 0x79, 0x4c, 0x00, 0x0f, 0x84, 0x88, 0x00,
    0x00, 0x00, 0xf3, 0x0f, 0x10, 0x0a
  };

  /* Exact 16B prologue of cFollowerComponent::FollowSymbol (srv 0x0aa4b0 / cli 0x0b5b20):
     mov [rsp+8],rbx; mov [rsp+0x10],rbp; mov [rsp+0x18],rsi; push rdi (7-arg ABI). */
  static const uint8_t sig_fol_stop[16] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57
  };

  if (!sj_srv_verify_bytes(g_srv_rvas->direct.fn_tr_update, sig_tr_upd, 8, "DB::cTransform::Update") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_get_vel, sig_p_vel, 8, "DB::cPhys::GetVel") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_get_mspeed, sig_p_mspd, 8, "DB::cPhys::GetMSpeed") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_done, sig_a_done, 8, "DB::cAnim::Done") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_len, sig_a_len, 8, "DB::cAnim::GetLen") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_time, sig_a_time, 8, "DB::cAnim::GetTime") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_nframes, sig_a_nfr, 8, "DB::cAnim::GetNFrames") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_get_frame, sig_a_fr, 8, "DB::cAnim::GetFrame") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_dtmult, sig_a_dt, 8, "DB::cAnim::SetDTMult") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_raytest, sig_a_rt, 8, "DB::cAnim::SetRayTest") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tile, sig_m_tile, 8, "DB::cMap::GetTile") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_is_vground, sig_m_vg, 8, "DB::cMap::IsVGround") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_tr_set_pos, sig_tr_sp, 8, "DB::cTransform::SetPos") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_set_pos, sig_p_sp, 8, "DB::cPhys::SetPos") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_phys_set_mvel, sig_p_mv, 8, "DB::cPhys::SetMVel") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_play, sig_a_pl, 8, "DB::cAnim::PlayAnim") ||
      !sj_srv_verify_bytes(g_srv_rvas->nv.mark_dirty, sig_nv_md, sizeof(sig_nv_md), "DB::cNetVar::MarkDirty") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tile_xy, sig_m_txy, 8, "DB::cMap::GetTileXY") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_tr_set_on_plat, sig_tr_plat, 8, "DB::cTr::SetOnPlat") ||
      !sj_srv_verify_bytes_masked(g_srv_rvas->direct.fn_anim_ovr_shade, sig_a_shd, mask_a_shd, sizeof(sig_a_shd), "DB::cAnim::OvrShade") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_erosion, sig_a_ero, 8, "DB::cAnim::SetErosion") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_hat_off, sig_a_hat, 8, "DB::cAnim::SetHatOff") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_snd_play1, sig_s_pl1, 8, "DB::cSnd::Play1") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_snd_play2, sig_s_pl2, 8, "DB::cSnd::Play2") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_hs_ctor, sig_hs_ct, 8, "DB::HashedStr::ctor") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_snd_setparam, sig_s_prm, 8, "DB::cSnd::SetParam") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_anim_set_csbo, sig_a_csb, 8, "DB::cAnim::SetCSBO") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_retire, sig_e_ret, 8, "DB::cEnt::Retire") ||
      !sj_srv_verify_bytes(g_srv_rvas->nv.nm_get_ent_by_netid, sig_nm_ge, 8, "DB::NM::GetEntByNID") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_em_create_ent, sig_em_ce, 8, "DB::cEM::CreateEnt") ||
#if FL_ROLE_CLIENT
      /* Only CreateEntity uses the allocator. That method stays stock
         when the peer owns the heap, all other signatures remain mandatory. */
      (!(fl_context.process.compat&FL_COMPAT_WILD) &&
       !sj_srv_verify_bytes(g_srv_rvas->direct.fn_klei_alloc, sig_k_alc, 8, "DB::KleiAlloc")) ||
#else
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_klei_alloc, sig_k_alc, 8, "DB::KleiAlloc") ||
#endif /* FL_ROLE_CLIENT */
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_proxy_ctor, sig_ep_ct, 8, "DB::EntProxy::ctor") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tcenter3, sig_m_tc3, 8, "DB::cMap::GetTCenter3") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_tile_visited, sig_m_tvis, 8, "DB::cMap::TileVisited") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_pos_to_cell, sig_pf_p2c, 8, "DB::cPF::PosToCell") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_has_hoppable, sig_pf_hop, 8, "DB::cPF::HasHoppable") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_add_wall, sig_pf_addw, 8, "DB::cPF::AddWall") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_pf_rem_wall, sig_pf_remw, 8, "DB::cPF::RemWall") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_can_pred_mvmt, sig_e_cpred, 8, "DB::cEnt::CanPredMvmt") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_tcoords, sig_m_tco, 8, "DB::cMap::GetTCoords") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_map_get_txy, sig_m_txy7, 8, "DB::cMap::GetTXY") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_fol_set_offset, sig_fol_off, sizeof(sig_fol_off), "DB::cFollower::SetOffset") ||
      !sj_srv_verify_bytes(g_srv_rvas->direct.fn_fol_stop, sig_fol_stop, sizeof(sig_fol_stop), "DB::cFollower::FollowSymbol")) {
    return 0;
  }
  g_srv_spawn_prefab_ok = 0;
  if (sj_srv_verify_bytes(g_srv_rvas->direct.fn_sim_call_lua, sig_sim_lua, sizeof(sig_sim_lua), "Spawn::Sim::CallLua") &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_ent_on_spawned, sig_e_onsp, 8, "Spawn::cEnt::OnSpawned") &&
      (g_srv_opt6_getent_hooked ||
       sj_srv_verify_bytes(g_srv_rvas->core.entmgr_get_by_guid, sig_em_getg, 8, "Spawn::cEM::GetByGUID")) &&
      sj_srv_verify_bytes(g_srv_rvas->direct.fn_nm_reference, sig_nm_ref, 8, "Spawn::cNM::Reference")) {
    g_srv_spawn_prefab_ok = 1;
  }
  g_srv_direct_verified = 1;
  return 1;
}

