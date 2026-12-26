      case 234: /* NV_ENTITY:set */
        if(n<1 || n>2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(n>1 && !tvisnil((b+1)) && !fl_text((b+1))) return -1;
        result=sj_srv_dir_nv_ent_set_nil_r28(obj,(n>1 && tvisstr((b+1)) ? strVdata((b+1)) : NULL));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 235: /* NV_ENTITY:set_local */
        if(n<1 || n>2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(n>1 && !tvisnil((b+1)) && !fl_text((b+1))) return -1;
        result=sj_srv_dir_nv_ent_set_local_nil_r28(obj,(n>1 && tvisstr((b+1)) ? strVdata((b+1)) : NULL));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 236: /* SIM:CreateEntity */
        if(n!=1) return -1;
        if (!fl_create_entity(L,obj)) return -1;
        fl_direct_usage[id]++; return 1;
      case 237: /* MAP:GetTileCenterPoint */
        if(n!=4) return -1;
        if(!fl_number(b+2)) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_map_get_tile_center_w6(obj,numV((b+1)),numV((b+3)),out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 238: /* MAP:TileVisited */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_map_tile_visited_w6(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 239: /* PATHFINDER:HasStaticHoppablePlatform */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_pf_has_hoppable_w6(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 240: /* PATHFINDER:AddWall */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_pf_add_wall_w6(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 241: /* PATHFINDER:RemoveWall */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_pf_rem_wall_w6(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 242: /* ENTITY:SetSelected */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_ent_set_selected_w6(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 243: /* ENTITY:CanPredictMovement */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_can_predict_w6(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 244: /* MAP:GetTileCoordsAtPoint */
        if(n!=4) return -1;
        if(!fl_number(b+2)) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_map_get_tile_coords_w7(obj,numV((b+1)),numV((b+3)),out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        L->top=b+2;
        fl_direct_usage[id]++; return 2;
      case 245: /* MAP:GetTileXYAtPoint */
        if(n!=4) return -1;
        if(!fl_number(b+2)) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_map_get_tile_xy_w7(obj,numV((b+1)),numV((b+3)),out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        L->top=b+2;
        fl_direct_usage[id]++; return 2;
      case 246: /* SIM:GetRealTime */
        if(n!=1) return -1;
        setnumV(b,sj_srv_dir_sim_get_realtime_w8(obj));
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 247: /* PHYSICS:ClearLocalCollisionMask */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_clr_local_cmask_w8(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 248: /* PHYSICS:SetLocalCollisionMask */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_phys_set_local_cmask_w8(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 249: /* PATHFINDER:GetPathTileIndexFromPoint */
        if(n!=4) return -1;
        if(!fl_number(b+2)) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_pf_get_tile_idx_w8(obj,numV((b+1)),numV((b+3)),out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        L->top=b+2;
        fl_direct_usage[id]++; return 2;
      case 250: /* MAP:GetSize */
        if(n!=1) return -1;
        result=sj_srv_dir_map_get_size_w8(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        L->top=b+2;
        fl_direct_usage[id]++; return 2;
      case 251: /* MAP:GetWorldSize */
        if(n!=1) return -1;
        result=sj_srv_dir_map_get_size_w8(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        L->top=b+2;
        fl_direct_usage[id]++; return 2;
