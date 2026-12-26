      case 32: /* PHYSICS:GetRadius */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_radius(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 33: /* PHYSICS:GetHeight */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_height(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 34: /* PHYSICS:GetMass */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_mass(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 35: /* PHYSICS:IsActive */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_is_active(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 36: /* PHYSICS:GetCollisionMask */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_cmask(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 37: /* PHYSICS:GetCollisionGroup */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_cgroup(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 38: /* PHYSICS:GetMotorVel */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_motor_vel(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 39: /* PHYSICS:GetVelocity */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_vel(obj,out);
        if(result<0) return -1;
        setnumV((b+0),out[0]);
        setnumV((b+1),out[1]);
        setnumV((b+2),out[2]);
        L->top=b+3;
        fl_direct_usage[id]++; return 3;
      case 40: /* PHYSICS:GetMotorSpeed */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_get_motor_speed(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 41: /* PHYSICS:SetMotorVel */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_phys_set_mvel(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 42: /* PHYSICS:SetMotorVelOverride */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_phys_set_mvelovr(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 43: /* PHYSICS:ClearMotorVelOverride */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_clr_mvelovr(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 44: /* PHYSICS:SetVel */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_phys_set_vel(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 45: /* PHYSICS:Stop */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_stop(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 46: /* PHYSICS:SetDamping */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_phys_set_damping(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 47: /* PHYSICS:Teleport */
        if(n!=4) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        if(!fl_number((b+3))) return -1;
        result=sj_srv_dir_phys_teleport(obj,numV((b+1)),numV((b+2)),numV((b+3)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 48: /* PHYSICS:SetCollisionMask */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_phys_set_cmask1(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 49: /* PHYSICS:CollidesWith */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_phys_coll_with(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 50: /* PHYSICS:ClearCollidesWith */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_phys_clr_collwith(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 51: /* PHYSICS:ClearCollisionMask */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_clr_cmask(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 52: /* PHYSICS:SetCollisionGroup */
        if(n!=2) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_phys_set_cgroup(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 53: /* PHYSICS:SetMass */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_phys_set_mass(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 54: /* PHYSICS:SetTempMass0 */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_phys_set_tmass0(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 55: /* PHYSICS:SetCollides */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_phys_set_collides(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 56: /* PHYSICS:SetActive */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_phys_set_active(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 57: /* PHYSICS:SetDontRemoveOnSleep */
        if(n!=2) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_phys_set_dontrem(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 58: /* PHYSICS:SetFriction */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_phys_set_frict(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 59: /* PHYSICS:SetRestitution */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_phys_set_restit(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 60: /* PHYSICS:ClearTransformationHistory */
        if(n!=1) return -1;
        result=sj_srv_dir_phys_clr_hist(obj);
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 61: /* PHYSICS:SetSphere */
        if(n!=2) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_phys_set_sphere(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 62: /* PHYSICS:SetCapsule */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_phys_set_capsule(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 63: /* PHYSICS:SetCylinder */
        if(n!=3) return -1;
        if(!fl_number((b+1))) return -1;
        if(!fl_number((b+2))) return -1;
        result=sj_srv_dir_phys_set_cylinder(obj,numV((b+1)),numV((b+2)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
