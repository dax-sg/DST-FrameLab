      case 16: /* TRANSFORM:SetPosition */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_tr_set_pos(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 17: /* TRANSFORM:GetWorldPosition */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_get_wpos(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 18: /* TRANSFORM:GetLocalPosition */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_get_lpos(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 19: /* TRANSFORM:GetScale */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_get_scale(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 20: /* TRANSFORM:SetScale */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_tr_set_scale(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 21: /* TRANSFORM:GetRotation */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_get_rot(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 22: /* TRANSFORM:SetRotation */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_tr_set_rot(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 23: /* TRANSFORM:UpdateTransform */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_update(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 24: /* TRANSFORM:GetFacing */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_get_facing(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 25: /* TRANSFORM:GetFacingRotation */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_get_facing_rot(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 26: /* TRANSFORM:SetNoFaced */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_set_nofaced(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 27: /* TRANSFORM:SetTwoFaced */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_set_twofaced(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 28: /* TRANSFORM:SetFourFaced */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_set_fourfaced(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 29: /* TRANSFORM:SetSixFaced */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_set_sixfaced(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 30: /* TRANSFORM:SetEightFaced */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_set_eightfaced(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 31: /* TRANSFORM:ClearTransformationHistory */
        if(n!=1) return -1;
        result=sj_srv_dir_tr_clr_hist(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
