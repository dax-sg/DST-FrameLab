      case 161: /* NV_FLOAT:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_float_set_local(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 162: /* NV_FLOAT:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_float_set(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 163: /* NV_FLOAT:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_float_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 164: /* NV_BYTE:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 165: /* NV_BYTE:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 166: /* NV_BYTE:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u8_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 167: /* NV_SHORTINT:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 168: /* NV_SHORTINT:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 169: /* NV_SHORTINT:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_s16_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 170: /* NV_USHORTINT:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 171: /* NV_USHORTINT:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 172: /* NV_USHORTINT:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u16_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 173: /* NV_INT:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set_local(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 174: /* NV_INT:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 175: /* NV_INT:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_s32_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 176: /* NV_UINT:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number(b+1) || numV(b+1)<0 || numV(b+1)>4294967295.) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set_local(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 177: /* NV_UINT:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number(b+1) || numV(b+1)<0 || numV(b+1)>4294967295.) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 178: /* NV_UINT:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u32_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 179: /* NV_BOOL:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_nv_bool_set_local(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 180: /* NV_BOOL:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_nv_bool_set(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 181: /* NV_BOOL:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_bool_val(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 182: /* NV_HASH:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        result=sj_srv_dir_nv_hash_set_local(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 183: /* NV_HASH:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        result=sj_srv_dir_nv_hash_set(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 184: /* NV_HASH:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u32_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 185: /* NV_TINYBYTE:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 186: /* NV_TINYBYTE:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 187: /* NV_TINYBYTE:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u8_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 188: /* NV_SMALLBYTE:set_local */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 189: /* NV_SMALLBYTE:set */
        if(n!=2) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 190: /* NV_SMALLBYTE:value */
        if(n!=1) return -1;
        if(!(fl_context.process.flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u8_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
