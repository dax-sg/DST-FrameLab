      case 1: /* ENTITY:GetGUID */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_get_guid(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 2: /* ENTITY:IsValid */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_is_valid(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 3: /* ENTITY:IsAwake */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_is_awake(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 4: /* ENTITY:IsVisible */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_is_visible(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 5: /* ENTITY:HasTag */
        if(n!=2) return -1;
#if FL_ROLE_CLIENT
        if(fl_tag_index && tvisstr(b+1)){
          const GCstr *text=strV(b+1);
          uint32_t hash;
          if(!fl_checked_tag_hash(text->hash,strdata(text),text->len,&hash))return -1;
          result=sj_srv_dir_ent_has_tag(obj,hash);
        } else {
          if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
          result=sj_srv_dir_ent_has_tag(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        }
#else
        if(tvisstr(b+1)) {
          if(!fl_checked_tag(strV(b+1),&tag_hash))return -1;
        } else {
          if(!fl_number(b+1) || numV(b+1)<0. || numV(b+1)>4294967295.)return -1;
          tag_hash=(uint32_t)numV(b+1);
        }
        result=sj_srv_dir_ent_has_tag(obj,tag_hash);
#endif /* FL_ROLE_CLIENT */
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 6: /* ENTITY:SetInLimbo */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_ent_set_in_limbo(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 7: /* ENTITY:Show */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_show(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 8: /* ENTITY:Hide */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_hide(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 9: /* ENTITY:SetCanSleep */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_ent_set_cansleep(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 10: /* ENTITY:SetClickable */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_ent_set_clickable(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 11: /* ENTITY:SetAABB */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_ent_set_aabb(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 12: /* ENTITY:SetPrefabName */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_ent_set_prefab(obj,strVdata((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 13: /* ENTITY:SetPristine */
        if(n!=1) return -1;
        result=sj_srv_dir_ent_set_pristine(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 14: /* ENTITY:AddTag */
        if(n!=2) return -1;
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_ent_add_tag(obj,strVdata((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 15: /* ENTITY:RemoveTag */
        if(n!=2) return -1;
#if FL_ROLE_CLIENT
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_ent_remove_tag(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
#else
        if(!tvisstr(b+1) || !fl_checked_tag(strV(b+1),&tag_hash))return -1;
        result=sj_srv_dir_ent_remove_tag(obj,tag_hash);
#endif /* FL_ROLE_CLIENT */
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
