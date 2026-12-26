      case 112: /* NETWORK:GetNetworkID */
        if(n!=1) return -1;
        result=sj_srv_dir_net_get_netid(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 113: /* NETWORK:GetPlayerAge */
        if(n!=1) return -1;
        result=sj_srv_dir_net_get_age(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 114: /* MAP:GetTile */
        if(n!=3) return -1;
        if(!fl_i32((b+1))) return -1;
        if(!fl_i32((b+2))) return -1;
        setnumV(b,sj_srv_dir_map_get_tile_xy(obj,(int32_t)numV((b+1)),(int32_t)numV((b+2))));
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 115: /* MAP:GetTileAtPoint */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        setnumV(b,sj_srv_dir_map_get_tile(obj,numV((b+1)),numV((b+2)),numV((b+3))));
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 116: /* MAP:IsVisualGroundAtPoint */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_map_is_vground(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 117: /* SIM:GetTick */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_tick(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 118: /* SIM:GetStaticTick */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_statick(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 119: /* SIM:GetStep */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_step(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 120: /* SIM:GetTickTime */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_ticktime(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 121: /* SIM:GetNumberOfEntities */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_nents(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 122: /* SIM:GetTimeScale */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_timescale(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 123: /* SIM:GetAmbientColour */
        if(n!=1) return -1;
        result=sj_srv_dir_sim_get_ambcol(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 124: /* NETPROXY:GetIsServer */
        if(n!=1) return -1;
        result=sj_srv_dir_np_is_server(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 125: /* NETPROXY:GetIsMasterSimulation */
        if(n!=1) return -1;
        result=sj_srv_dir_np_is_server(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 126: /* NETPROXY:GetIsClient */
        if(n!=1) return -1;
        result=sj_srv_dir_np_is_client(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 127: /* NETPROXY:IsDedicated */
        if(n!=1) return -1;
        result=(g_srv_rvas->is_client ? sj_srv_dir_np_const_false(obj) : sj_srv_dir_np_const_true(obj));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 128: /* NETPROXY:GetIsHosting */
        if(n!=1) return -1;
        result=(g_srv_rvas->is_client ? sj_srv_dir_np_client_is_hosting(obj) : sj_srv_dir_np_const_true(obj));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 129: /* NETPROXY:GetPVPEnabled */
        if(n!=1) return -1;
        result=sj_srv_dir_np_get_pvp(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 130: /* NETPROXY:GetServerIsDedicated */
        if(n!=1) return -1;
        result=sj_srv_dir_np_get_srvded(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 131: /* NETPROXY:GetServerIsClientHosted */
        if(n!=1) return -1;
        result=sj_srv_dir_np_get_srvclihost(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 132: /* NETPROXY:GetServerMaxPlayers */
        if(n!=1) return -1;
        result=sj_srv_dir_np_get_maxplayers(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
