      case 64: /* ANIMSTATE:IsCurrentAnimation */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_is_cur(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 65: /* ANIMSTATE:GetCurrentFacing */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_facing(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 66: /* ANIMSTATE:AnimDone */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_done(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 67: /* ANIMSTATE:GetCurrentAnimationLength */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_len(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 68: /* ANIMSTATE:GetCurrentAnimationTime */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_time(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 69: /* ANIMSTATE:GetCurrentAnimationNumFrames */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_nframes(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 70: /* ANIMSTATE:GetCurrentAnimationFrame */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_frame(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 71: /* ANIMSTATE:SetDeltaTimeMultiplier */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_dtmult(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 72: /* ANIMSTATE:SetRayTestOnBB */
        if(n!=2) return -1;
        result=sj_srv_dir_anim_set_raytest(obj,(n>1 && tvistruecond((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 73: /* ANIMSTATE:PlayAnimation */
        if(n<2 || n>3) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_play_r26(obj,strVdata((b+1)),(n>2 && tvistruecond((b+2))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 74: /* ANIMSTATE:PushAnimation */
        if(n!=3) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        if(!tvisbool((b+2))) return -1;
        result=sj_srv_dir_anim_push2(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))),tvistrue((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 75: /* ANIMSTATE:SetBuild */
        if(n!=2) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        result=sj_srv_dir_anim_set_build(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 76: /* ANIMSTATE:BuildHasSymbol */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_build_has_sym(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 77: /* ANIMSTATE:SetBank */
        if(n!=2) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        result=sj_srv_dir_anim_set_bank(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 78: /* ANIMSTATE:SetBankAndPlayAnimation */
        if(n!=3) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        if(!fl_text((b+2)) && !(fl_number((b+2)) && numV((b+2))>=0. && numV((b+2))<=4294967295.)) return -1;
        result=sj_srv_dir_anim_set_bank_play(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))),(tvisstr((b+2))?sj_srv_gcstr_klei_hash(strV((b+2))):(uint32_t)numV((b+2))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 79: /* ANIMSTATE:SetLayer */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_anim_set_layer(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 80: /* ANIMSTATE:GetLayer */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_layer(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 81: /* ANIMSTATE:SetScale */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_anim_set_scale(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 82: /* ANIMSTATE:SetDepthTestEnabled */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_anim_set_dtest(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 83: /* ANIMSTATE:SetDepthWriteEnabled */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_anim_set_dwrite(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 84: /* ANIMSTATE:SetDepthBias */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_dbias(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 85: /* ANIMSTATE:Hide */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_hide(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 86: /* ANIMSTATE:Show */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_show(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 87: /* ANIMSTATE:HideSymbol */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_hide_sym(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 88: /* ANIMSTATE:ShowSymbol */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_show_sym(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 89: /* ANIMSTATE:Pause */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_pause(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 90: /* ANIMSTATE:Resume */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_resume(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 91: /* ANIMSTATE:SetPercent */
        if(n!=3) return -1;
        if(!fl_text((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_anim_set_pct(obj,sj_srv_gcstr_klei_hash(strV((b+1))),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 92: /* ANIMSTATE:SetHue */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_hue(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 93: /* ANIMSTATE:SetSaturation */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_sat(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 94: /* ANIMSTATE:SetBrightness */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_bri(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 95: /* ANIMSTATE:SetTime */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_time(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 96: /* ANIMSTATE:SetFrame */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_anim_set_frame(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 97: /* ANIMSTATE:ClearAllOverrideSymbols */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_clr_allsym(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 98: /* ANIMSTATE:ClearOverrideSymbol */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_clr_sym(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 99: /* ANIMSTATE:SetFinalOffset */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_anim_set_finoff(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 100: /* ANIMSTATE:SetSortOrder */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_anim_set_sortord(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 101: /* ANIMSTATE:GetSortOrder */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_sortord(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 102: /* ANIMSTATE:SetOrientation */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_anim_set_orient1(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 103: /* ANIMSTATE:ClearBloomEffectHandle */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_clr_bloom(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 104: /* ANIMSTATE:SetBloomEffectHandle */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_anim_set_bloom(obj,strVdata((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 105: /* ANIMSTATE:SetHaunted */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_anim_set_haunted(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 106: /* ANIMSTATE:SetLightOverride */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_anim_set_lightovr(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 107: /* ANIMSTATE:SetFloatParams */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_anim_set_floatp(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 108: /* ANIMSTATE:UsePointFiltering */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_anim_use_ptfilt(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 109: /* ANIMSTATE:GetCurrentAnimationHash */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_curhash(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 110: /* ANIMSTATE:GetBankHash */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_get_bankhash(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 111: /* ANIMSTATE:MakeFacingDirty */
        if(n!=1) return -1;
        result=sj_srv_dir_anim_make_fdirty(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
