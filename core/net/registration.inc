static int sj_install_opt3_net_pacing(int *out_phys_defer)
{
  static const uint8_t sig_on_frame[16] = {
    0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
    0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec
  };
  static const uint8_t sig_rm3_dtor[16] = {
    0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89,
#if FL_ABI_ORIGINAL
    0x74, 0x24, 0x40, 0x48, 0x8d, 0x05, 0x6e, 0xdb
#elif FL_GAME_BUILD == 768999
    0x74, 0x24, 0x40, 0x48, 0x8d, 0x05, 0x7e, 0xf5
#else
    0x74, 0x24, 0x40, 0x48, 0x8d, 0x05, 0x0e, 0xf7
#endif
  };
  static const uint8_t sig_phys_add[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
#if FL_ABI_ORIGINAL
    0x51, 0x78, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xd2
#else
    0x91, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_phys_remove[16] = {
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
#if FL_ABI_ORIGINAL
    0x41, 0x78, 0x48, 0x8b, 0xd9, 0x48, 0x85, 0xc0
#else
    0x81, 0xb8, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xd9
#endif
  };
  static const uint8_t sig_phys_dtor[16] = {
    FL_SIG_PHYS_DTOR
  };
  static const uint8_t sig_bt_set_com[8] = {
    0x8b, 0x81, 0xe8, 0x00, 0x00, 0x00, 0xd1, 0xe8
  };

  /* Direct helper 8-byte (4-byte for bs_ignore_bits) signature table */
  static const struct {
    uintptr_t rva;
    uint8_t   sig[8];
    size_t    len;
    const char *name;
  } helpers[] = {
    { FL_RVA_RM3_CHECK_FLOW, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x83}, 8, "rm3_check_flow" },
    { FL_RVA_RAKNET_GUID_INIT, {0xb8, 0xff, 0xff, 0x00, 0x00, 0x66, 0x89, 0x41}, 8, "raknet_guid_init" },
    { FL_RVA_BS_INIT_DEFAULT, {0x33, 0xc0, 0xc7, 0x41, 0x04, 0x00, 0x08, 0x00}, 8, "bs_init_default" },
    { FL_RVA_BS_INIT_BUF, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "bs_init_buf" },
    { FL_RVA_BS_DTOR, {0x48, 0x83, 0xec, 0x28, 0x80, 0x79, 0x18, 0x00}, 8, "bs_dtor" },
    { FL_RVA_BS_RESET, {0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x08, 0xc3}, 8, "bs_reset" },
    { FL_RVA_BS_READ_BIT, {0x44, 0x8b, 0x49, 0x08, 0x8b, 0x01, 0x4c, 0x8b}, 8, "bs_read_bit" },
    { FL_RVA_BS_READ_BITS, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74}, 8, "bs_read_bits" },
    { FL_RVA_BS_IGNORE_BITS, {0x01, 0x51, 0x08, 0xc3, 0x00, 0x00, 0x00, 0x00}, 4, "bs_ignore_bits" },
    { FL_RVA_BS_IGNORE_BYTES, {0x8d, 0x04, 0xd5, 0x00, 0x00, 0x00, 0x00, 0x01}, 8, "bs_ignore_bytes" },
    { FL_RVA_BS_READ_BS, {0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x49, 0x08}, 8, "bs_read_bs" },
    { FL_RVA_BS_UNREAD_BITS, {0x8b, 0x51, 0x08, 0x8b, 0x01, 0x3b, 0xd0, 0x76}, 8, "bs_unread_bits" },
    { FL_RVA_BS_READ_U32, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "bs_read_u32" },
    { FL_RVA_BS_READ_U64, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57, 0x48, 0x83}, 8, "bs_read_u64" },
    { FL_RVA_NETID_GET_OBJ, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}, 8, "netid_get_obj" },
    { FL_RVA_CONN_SET_CONSTR, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}, 8, "conn_set_constr" },
    { FL_RVA_RM3_REF_INTERNAL, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x54}, 8, "rm3_ref_internal" },
    { FL_RVA_CONN_ADD_CONSTR, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x74}, 8, "conn_add_constr" },
    { FL_RVA_CONN_ADD_QUERY, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c}, 8, "conn_add_query" },
    { FL_RVA_RM3_BCAST_DESTR, {0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x54, 0x41, 0x55}, 8, "rm3_bcast_destr" },
    { FL_RVA_RM3_DEREF, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c}, 8, "rm3_deref" },
    { FL_RVA_RM3_ON_SERIALIZE, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}, 8, "rm3_on_serialize" }
  };

  size_t i;
  uintptr_t o_frame = 0, o_dtor = 0, o_recv = 0, o_closed = 0;
  uintptr_t o_phys_add = 0, o_phys_rem = 0, o_phys_dtor = 0;

  *out_phys_defer = 0;

  /* Verify all 4 hook sites and all 22 helper RVAs BEFORE patching anything. */
  if (!sj_srv_verify_bytes(FL_RVA_RM3_FRAME, sig_on_frame, sizeof(sig_on_frame), "RM3::OnFramePacket") ||
      !sj_srv_verify_bytes(FL_RVA_RM3_DTOR, sig_rm3_dtor, sizeof(sig_rm3_dtor), "RM3::dtor") ||
      !sj_srv_verify_vtable_slot(FL_RVA_PEER_TABLE, 0xb8 / 8, FL_RVA_PEER_RECEIVE, "RakPeer::Receive") ||
      !sj_srv_verify_vtable_slot(FL_RVA_RM_TABLE, 0x38 / 8, FL_RVA_RM_CLOSED, "cNetworkRM::OnClosedConn")) {
    return 0;
  }
  for (i = 0; i < sizeof(helpers) / sizeof(helpers[0]); i++) {
    /* Unified engine Opt 31 already verified & detoured rm3_bcast_destr / rm3_deref
       before sj_dst_opt_win64_install runs; skip redundant raw-prologue check. */
    if ((helpers[i].rva == FL_RVA_RM3_BCAST_DESTR || helpers[i].rva == FL_RVA_RM3_DEREF) &&
        sj_dst_opt_win64_server_rm3_deref_hooks_active()) {
      continue;
    }
    if (!sj_srv_verify_bytes(helpers[i].rva, helpers[i].sig, helpers[i].len, helpers[i].name))
      return 0;
  }

  g_rm3_check_flow        = (rm3_check_flow_fn)(g_opt_exe_base + FL_RVA_RM3_CHECK_FLOW);
  g_raknet_guid_init      = (raknet_guid_init_fn)(g_opt_exe_base + FL_RVA_RAKNET_GUID_INIT);
  g_bs_init_default       = (bs_init_default_fn)(g_opt_exe_base + FL_RVA_BS_INIT_DEFAULT);
  g_bs_init_buf           = (bs_init_buf_fn)(g_opt_exe_base + FL_RVA_BS_INIT_BUF);
  g_bs_dtor               = (bs_dtor_fn)(g_opt_exe_base + FL_RVA_BS_DTOR);
  g_bs_reset              = (bs_reset_fn)(g_opt_exe_base + FL_RVA_BS_RESET);
  g_bs_read_bit           = (bs_read_bit_fn)(g_opt_exe_base + FL_RVA_BS_READ_BIT);
  g_bs_read_bits          = (bs_read_bits_fn)(g_opt_exe_base + FL_RVA_BS_READ_BITS);
  g_bs_ignore_bits        = (bs_ignore_bits_fn)(g_opt_exe_base + FL_RVA_BS_IGNORE_BITS);
  g_bs_ignore_bytes       = (bs_ignore_bytes_fn)(g_opt_exe_base + FL_RVA_BS_IGNORE_BYTES);
  g_bs_read_bs            = (bs_read_bs_fn)(g_opt_exe_base + FL_RVA_BS_READ_BS);
  g_bs_unread_bits        = (bs_unread_bits_fn)(g_opt_exe_base + FL_RVA_BS_UNREAD_BITS);
  g_bs_read_u32           = (bs_read_u32_fn)(g_opt_exe_base + FL_RVA_BS_READ_U32);
  g_bs_read_u64           = (bs_read_u64_fn)(g_opt_exe_base + FL_RVA_BS_READ_U64);
  g_netid_get_obj         = (netid_get_obj_fn)(g_opt_exe_base + FL_RVA_NETID_GET_OBJ);
  g_conn_set_constr       = (conn_set_constr_fn)(g_opt_exe_base + FL_RVA_CONN_SET_CONSTR);
  g_rm3_ref_internal      = (rm3_ref_internal_fn)(g_opt_exe_base + FL_RVA_RM3_REF_INTERNAL);
  g_conn_add_constr       = (conn_add_constr_fn)(g_opt_exe_base + FL_RVA_CONN_ADD_CONSTR);
  g_conn_add_query        = (conn_add_query_fn)(g_opt_exe_base + FL_RVA_CONN_ADD_QUERY);
  g_rm3_bcast_destr       = (rm3_bcast_destr_fn)(g_opt_exe_base + FL_RVA_RM3_BCAST_DESTR);
  g_rm3_deref             = (rm3_deref_fn)(g_opt_exe_base + FL_RVA_RM3_DEREF);
  g_rm3_on_serialize      = (rm3_on_serialize_fn)(g_opt_exe_base + FL_RVA_RM3_ON_SERIALIZE);
  g_destruct_min_bits_ptr = (uint32_t *)(g_opt_exe_base + FL_RVA_DESTRUCT_MIN_BITS);

  if (!sj_srv_install_detour(FL_RVA_RM3_FRAME, sig_on_frame, sizeof(sig_on_frame), 5,
                             (uintptr_t)sj_on_frame_packet_hook, &o_frame,
                             "RM3::OnFramePacket")) {
    return 0;
  }
  g_orig_on_frame_packet = (rm3_on_frame_packet_fn)o_frame;

  if (!sj_srv_install_detour(FL_RVA_RM3_DTOR, sig_rm3_dtor, sizeof(sig_rm3_dtor), 6,
                             (uintptr_t)sj_rm3_dtor_hook, &o_dtor,
                             "RM3::dtor")) {
    return 0;
  }
  g_orig_rm3_dtor = (rm3_dtor_fn)o_dtor;

  if (!sj_srv_patch_vtable_slot(FL_RVA_PEER_TABLE, 0xb8 / 8, FL_RVA_PEER_RECEIVE,
                                (uintptr_t)sj_rakpeer_receive_hook, &o_recv,
                                "RakPeer::Receive")) {
    return 0;
  }
  g_orig_rakpeer_receive = (rakpeer_receive_fn)o_recv;

  if (!sj_srv_patch_vtable_slot(FL_RVA_RM_TABLE, 0x38 / 8, FL_RVA_RM_CLOSED,
                                (uintptr_t)sj_on_closed_conn_hook, &o_closed,
                                "cNetworkRM::OnClosedConn")) {
    return 0;
  }
  g_orig_on_closed_conn = (rm3_on_closed_conn_fn)o_closed;

  g_opt3_ready = 1;

  /* Verify & install PhysicsComponent deferral hooks so bodies constructed at
     (0,0,0) during multi-frame PHASE_CONSTRUCT don't stack in Bullet before
     PHASE_SERIALIZE positions them. Cleanup hooks (~PhysicsComponent inlines
     RemoveRigidBody!) are installed BEFORE AddRigidBody. */
  if (sj_srv_verify_bytes(FL_RVA_PHYS_ADD, sig_phys_add, sizeof(sig_phys_add), "Physics::AddRigidBody") &&
      sj_srv_verify_bytes(FL_RVA_PHYS_REMOVE, sig_phys_remove, sizeof(sig_phys_remove), "Physics::RemoveRigidBody") &&
      sj_srv_verify_bytes(FL_RVA_PHYS_DTOR, sig_phys_dtor, sizeof(sig_phys_dtor), "Physics::~PhysicsComponent") &&
      sj_srv_verify_bytes(FL_RVA_SET_CENTER_MASS, sig_bt_set_com, sizeof(sig_bt_set_com), "btRigidBody::setComXform")) {
    g_bt_set_com_xform = (bt_set_com_xform_fn)(g_opt_exe_base + FL_RVA_SET_CENTER_MASS);
    if (sj_srv_install_detour(FL_RVA_PHYS_REMOVE, sig_phys_remove, sizeof(sig_phys_remove), 6,
                              (uintptr_t)sj_phys_remove_rigid_body_hook, &o_phys_rem,
                              "Physics::RemoveRigidBody")) {
      g_orig_phys_remove_body = (phys_rigid_body_fn)o_phys_rem;
      if (sj_srv_install_detour(FL_RVA_PHYS_DTOR, sig_phys_dtor, sizeof(sig_phys_dtor), 6,
                                (uintptr_t)sj_phys_dtor_hook, &o_phys_dtor,
                                "Physics::~PhysicsComponent")) {
        g_orig_phys_dtor = (phys_dtor_fn)o_phys_dtor;
        if (sj_srv_install_detour(FL_RVA_PHYS_ADD, sig_phys_add, sizeof(sig_phys_add), 6,
                                  (uintptr_t)sj_phys_add_rigid_body_hook, &o_phys_add,
                                  "Physics::AddRigidBody")) {
          g_orig_phys_add_body = (phys_rigid_body_fn)o_phys_add;
          g_opt3_phys_defer = 1;
          *out_phys_defer = 1;
        }
      }
    }
  }

  return 1;
}

