/* Route only the VM-dependent calls after core.vm announces a new state. */
#if LJ_HASGCARENA
int fl_arena_entry(int op,void *obj,lua_State *L,int idx) {
    switch(op) {
      case 0:return fl_identify_vm(L);
#if defined(FL_LOCAL_MOD)
      case -2:return fl_open_vm()==2 && fl_vm_layout(L) && mainthread(G(L))==L;
#endif
#if defined(FL_LINKED)
      case -1:return fl_open_vm();
#endif
      case 1:return sj_srv_luna_thunk_dispatch(L,idx);
      case 2:return sj_srv_sim_find_entities_fast(obj,L);
      case 3:return sj_srv_kleiloadlua_hook(L);
      case 4:return sj_srv_toarrayornil_hook(L);
      case 5:return sj_srv_nv_set_dispatch(obj,L,idx);
      case 6:return sj_srv_map_get_tcoords_hook(obj,L);
      case 7:return sj_srv_map_get_txy_hook(obj,L);
      case 8:return sj_srv_ent_has_any_tag_hook(obj,L);
      case 9:return sj_srv_ent_has_all_tags_hook(obj,L);
      case 10:return sj_srv_phys_set_cmask_hook(obj,L);
      case 11:return sj_srv_ent_set_parent_hook(obj,L);
      case 12:return sj_srv_pf_isclear_hook(obj,L);
      case 13:return sj_srv_sim_find_ents_reg_hook(obj,L);
      case 14:sj_srv_phys_update_active_hook(obj,(uint8_t)idx);return 0;
      default:return 0;
    }
}
#endif
