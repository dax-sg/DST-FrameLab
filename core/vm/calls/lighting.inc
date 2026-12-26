      case 133: /* LIGHT:Enable */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_light_enable(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 134: /* LIGHT:IsEnabled */
        if(n!=1) return -1;
        result=sj_srv_dir_light_is_enabled(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 135: /* LIGHT:SetRadius */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_light_set_rad(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 136: /* LIGHT:GetRadius */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_rad(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 137: /* LIGHT:SetFalloff */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_light_set_falloff(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 138: /* LIGHT:GetFalloff */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_falloff(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 139: /* LIGHT:SetIntensity */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_light_set_intens(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 140: /* LIGHT:GetIntensity */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_intens(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 141: /* LIGHT:SetColour */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_light_set_colour(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 142: /* LIGHT:EnableClientModulation */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_light_en_climod(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 143: /* LIGHTW:IsInLight */
        if(n!=1) return -1;
        result=sj_srv_dir_lw_is_in_light(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 144: /* LIGHTW:GetTimeInLight */
        if(n!=1) return -1;
        result=sj_srv_dir_lw_time_in_light(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 145: /* LIGHTW:GetTimeInDark */
        if(n!=1) return -1;
        result=sj_srv_dir_lw_time_in_dark(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 146: /* LIGHTW:GetLightValue */
        if(n!=1) return -1;
        result=sj_srv_dir_light_get_intens(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 147: /* DYNSHAD:SetSize */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_ds_set_size(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 148: /* DYNSHAD:Enable */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_ds_enable(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 149: /* MINIMAP:SetIcon */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_mm_set_icon(obj,strVdata((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 150: /* MINIMAP:SetPriority */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_mm_set_prio(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 151: /* MINIMAP:SetEnabled */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_mm_set_enabled(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 152: /* SOUND:KillSound */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_snd_kill(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 153: /* SOUND:KillAllSounds */
        if(n!=1) return -1;
        result=sj_srv_dir_snd_killall(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 154: /* SOUND:PlaySound */
        if(n<2 || n>3) return -1;
        if(!fl_text((b+1))) return -1;
        if(n>2 && !tvisnil((b+2)) && !fl_text((b+2))) return -1;
        result=sj_srv_dir_snd_play_r27(obj,strVdata((b+1)),(n>2 && tvisstr((b+2)) ? strVdata((b+2)) : NULL));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 155: /* SOUND:SetVolume */
        if(n!=3) return -1;
        if(!fl_text((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_snd_set_vol(obj,sj_srv_gcstr_klei_hash(strV((b+1))),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 156: /* SOUND:PlayingSound */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_snd_playing(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 157: /* SOUND:SetMute */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_snd_set_mute(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 158: /* FOLLOWER:SetOffset */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_fol_set_offset(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 159: /* FOLLOWER:StopFollowing */
        if(n!=1) return -1;
        result=sj_srv_dir_fol_stop(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 160: /* FOLLOWER:IsFollowing */
        if(n!=1) return -1;
        result=sj_srv_dir_fol_is_following(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
