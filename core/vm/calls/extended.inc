      case 191: /* LIGHTW:SetLightThresh */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_lw_set_lthresh(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 192: /* LIGHTW:SetDarkThresh */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_lw_set_dthresh(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 193: /* LIGHTW:SetMinLightThresh */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_lw_set_mthresh(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 194: /* LIGHT:GetCalculatedRadius */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_calcrad(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 195: /* LIGHT:GetColour */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_colour(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 196: /* LIGHT:SetDisableOnSceneRemoval */
        if(n!=2) return -1;
        result=sj_srv_dir_light_set_dissr(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 197: /* LIGHT:GetDisableOnSceneRemoval */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_dissr(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 198: /* MINIMAP:SetCanUseCache */
        if(n!=2) return -1;
        result=sj_srv_dir_mm_set_canucache(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 199: /* MINIMAP:SetIsProxy */
        if(n!=2) return -1;
        result=sj_srv_dir_mm_set_isproxy(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 200: /* MINIMAP:SetAlwaysOutsideVRS */
        if(n!=2) return -1;
        result=sj_srv_dir_mm_set_alwoutvrs(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 201: /* MINIMAP:GetAlwaysOutsideVRS */
        if(n!=1) return -1;
        result=sj_srv_dir_mm_get_alwoutvrs(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 202: /* SOUND:OverrideVolumeMultiplier */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_snd_overvolmult(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 203: /* GCREEP:OnCreep */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_gc_on_creep(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 204: /* ROADMGR:IsOnRoad */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_rm_is_on_road(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 205: /* PATHFINDER:HasWall */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_pf_has_wall(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 206: /* PATHFINDER:GetSearchStatus */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_pf_get_status(obj,(int32_t)numV((b+1)),out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 207: /* PATHFINDER:KillSearch */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_pf_kill_search(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 208: /* MAP:IsNotValidGroundAtPoint */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_map_is_notvalid(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 209: /* MAP:GetNodeIdAtPoint */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        setnumV(b,sj_srv_dir_map_get_nodeid_pt(obj,numV((b+1)),numV((b+2)),numV((b+3))));
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 210: /* MAP:GetTileNodeId */
        if(n!=3) return -1;
        if(!fl_i32((b+1))) return -1;
        if(!fl_i32((b+2))) return -1;
        setnumV(b,sj_srv_dir_map_get_tilenode(obj,(int32_t)numV((b+1)),(int32_t)numV((b+2))));
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 211: /* MAP:GetIslandAtPoint */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        setnumV(b,sj_srv_dir_map_get_island(obj,numV((b+1)),numV((b+2)),numV((b+3))));
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 212: /* NETWORK:GetUserFlags */
        if(n!=1) return -1;
        result=sj_srv_dir_net_get_uflags(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 213: /* NETWORK:IsServerAdmin */
        if(n!=1) return -1;
        result=sj_srv_dir_net_is_admin(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 214: /* NETWORK:IsConsecutiveMatch */
        if(n!=1) return -1;
        result=sj_srv_dir_net_is_consec(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 215: /* NETWORK:IsPlayingWithFriends */
        if(n!=1) return -1;
        result=sj_srv_dir_net_is_friends(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 216: /* NETWORK:IsBorrowed */
        if(n!=1) return -1;
        result=sj_srv_dir_net_is_borrowed(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 217: /* ENTITY:HasAnyTag */
        if(n<2 || n>4) return -1;
        if(!fl_text((b+1))) return -1;
        if(n>2 && !tvisnil((b+2)) && !fl_text((b+2))) return -1;
        if(n>3 && !tvisnil((b+3)) && !fl_text((b+3))) return -1;
        result=sj_srv_dir_ent_has_any_tag_r26(obj,strVdata((b+1)),(n>2 && tvisstr((b+2)) ? strVdata((b+2)) : NULL),(n>3 && tvisstr((b+3)) ? strVdata((b+3)) : NULL));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 218: /* ENTITY:HasAllTags */
        if(n<2 || n>4) return -1;
        if(!fl_text((b+1))) return -1;
        if(n>2 && !tvisnil((b+2)) && !fl_text((b+2))) return -1;
        if(n>3 && !tvisnil((b+3)) && !fl_text((b+3))) return -1;
        result=sj_srv_dir_ent_has_all_tags_r26(obj,strVdata((b+1)),(n>2 && tvisstr((b+2)) ? strVdata((b+2)) : NULL),(n>3 && tvisstr((b+3)) ? strVdata((b+3)) : NULL));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 219: /* TRANSFORM:SetIsOnPlatform */
        if(n!=2) return -1;
        result=sj_srv_dir_tr_set_on_platform(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 220: /* PHYSICS:IsPassable */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_is_passable(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 221: /* PHYSICS:CheckGridOffset */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_phys_check_grid(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 222: /* ANIMSTATE:GetInheritsSortKey */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_inh_sort(obj);
        if(result<0) return -1;
        if(result==2) setnilV(b); else setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 223: /* ANIMSTATE:SetInheritsSortKey */
        if(n!=2) return -1;
        result=sj_srv_dir_anim_set_inh_sort(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 224: /* ANIMSTATE:GetHue */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_hue(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 225: /* ANIMSTATE:GetSaturation */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_sat(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 226: /* ANIMSTATE:GetBrightness */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_bri(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 227: /* ANIMSTATE:OverrideShade */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_ovr_shade(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 228: /* ANIMSTATE:SetErosionParams */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_anim_set_erosion(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 229: /* ANIMSTATE:SetHatOffset */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_anim_set_hat_off(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 230: /* SOUND:SetParameter */
        if(n!=4) return -1;
        if(!fl_text((b+1))) return -1;
        if(!fl_text((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_snd_set_param_r27(obj,strVdata((b+1)),strVdata((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 231: /* ANIMSTATE:SetClientsideBuildOverride */
        if(n!=4) return -1;
        if(!fl_text((b+1))) return -1;
        if(!fl_text((b+2))) return -1;
        if(!fl_text((b+3))) return -1;
        result=sj_srv_dir_anim_set_csbo_r27(obj,strVdata((b+1)),strVdata((b+2)),strVdata((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 232: /* ENTITY:Retire */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_retire_r27(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
