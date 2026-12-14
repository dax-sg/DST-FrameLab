/* Generated from the MIT-licensed StarveJIT Win64 leaf descriptors.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * FrameLab uses ordinary, guarded C calls inside the existing game thunk.
 * No modifications to the LuaJIT2 recorder, tracing or compiler. */
#include "create.inc"
typedef struct { uint8_t cls; const char *name; } FlMethod;
FL_GLOBAL uint16_t fl_map[SJ_DST_WIN64_LUNA_NCLASSES][1024];
static const FlMethod fl_method[]={{0,NULL},
  {SJ_WIN64_LUNA_ENTITY,"GetGUID"},
  {SJ_WIN64_LUNA_ENTITY,"IsValid"},
  {SJ_WIN64_LUNA_ENTITY,"IsAwake"},
  {SJ_WIN64_LUNA_ENTITY,"IsVisible"},
  {SJ_WIN64_LUNA_ENTITY,"HasTag"},
  {SJ_WIN64_LUNA_ENTITY,"SetInLimbo"},
  {SJ_WIN64_LUNA_ENTITY,"Show"},
  {SJ_WIN64_LUNA_ENTITY,"Hide"},
  {SJ_WIN64_LUNA_ENTITY,"SetCanSleep"},
  {SJ_WIN64_LUNA_ENTITY,"SetClickable"},
  {SJ_WIN64_LUNA_ENTITY,"SetAABB"},
  {SJ_WIN64_LUNA_ENTITY,"SetPrefabName"},
  {SJ_WIN64_LUNA_ENTITY,"SetPristine"},
  {SJ_WIN64_LUNA_ENTITY,"AddTag"},
  {SJ_WIN64_LUNA_ENTITY,"RemoveTag"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetPosition"},
  {SJ_WIN64_LUNA_TRANSFORM,"GetWorldPosition"},
  {SJ_WIN64_LUNA_TRANSFORM,"GetLocalPosition"},
  {SJ_WIN64_LUNA_TRANSFORM,"GetScale"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetScale"},
  {SJ_WIN64_LUNA_TRANSFORM,"GetRotation"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetRotation"},
  {SJ_WIN64_LUNA_TRANSFORM,"UpdateTransform"},
  {SJ_WIN64_LUNA_TRANSFORM,"GetFacing"},
  {SJ_WIN64_LUNA_TRANSFORM,"GetFacingRotation"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetNoFaced"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetTwoFaced"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetFourFaced"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetSixFaced"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetEightFaced"},
  {SJ_WIN64_LUNA_TRANSFORM,"ClearTransformationHistory"},
  {SJ_WIN64_LUNA_PHYSICS,"GetRadius"},
  {SJ_WIN64_LUNA_PHYSICS,"GetHeight"},
  {SJ_WIN64_LUNA_PHYSICS,"GetMass"},
  {SJ_WIN64_LUNA_PHYSICS,"IsActive"},
  {SJ_WIN64_LUNA_PHYSICS,"GetCollisionMask"},
  {SJ_WIN64_LUNA_PHYSICS,"GetCollisionGroup"},
  {SJ_WIN64_LUNA_PHYSICS,"GetMotorVel"},
  {SJ_WIN64_LUNA_PHYSICS,"GetVelocity"},
  {SJ_WIN64_LUNA_PHYSICS,"GetMotorSpeed"},
  {SJ_WIN64_LUNA_PHYSICS,"SetMotorVel"},
  {SJ_WIN64_LUNA_PHYSICS,"SetMotorVelOverride"},
  {SJ_WIN64_LUNA_PHYSICS,"ClearMotorVelOverride"},
  {SJ_WIN64_LUNA_PHYSICS,"SetVel"},
  {SJ_WIN64_LUNA_PHYSICS,"Stop"},
  {SJ_WIN64_LUNA_PHYSICS,"SetDamping"},
  {SJ_WIN64_LUNA_PHYSICS,"Teleport"},
  {SJ_WIN64_LUNA_PHYSICS,"SetCollisionMask"},
  {SJ_WIN64_LUNA_PHYSICS,"CollidesWith"},
  {SJ_WIN64_LUNA_PHYSICS,"ClearCollidesWith"},
  {SJ_WIN64_LUNA_PHYSICS,"ClearCollisionMask"},
  {SJ_WIN64_LUNA_PHYSICS,"SetCollisionGroup"},
  {SJ_WIN64_LUNA_PHYSICS,"SetMass"},
  {SJ_WIN64_LUNA_PHYSICS,"SetTempMass0"},
  {SJ_WIN64_LUNA_PHYSICS,"SetCollides"},
  {SJ_WIN64_LUNA_PHYSICS,"SetActive"},
  {SJ_WIN64_LUNA_PHYSICS,"SetDontRemoveOnSleep"},
  {SJ_WIN64_LUNA_PHYSICS,"SetFriction"},
  {SJ_WIN64_LUNA_PHYSICS,"SetRestitution"},
  {SJ_WIN64_LUNA_PHYSICS,"ClearTransformationHistory"},
  {SJ_WIN64_LUNA_PHYSICS,"SetSphere"},
  {SJ_WIN64_LUNA_PHYSICS,"SetCapsule"},
  {SJ_WIN64_LUNA_PHYSICS,"SetCylinder"},
  {SJ_WIN64_LUNA_ANIMSTATE,"IsCurrentAnimation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetCurrentFacing"},
  {SJ_WIN64_LUNA_ANIMSTATE,"AnimDone"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetCurrentAnimationLength"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetCurrentAnimationTime"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetCurrentAnimationNumFrames"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetCurrentAnimationFrame"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetDeltaTimeMultiplier"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetRayTestOnBB"},
  {SJ_WIN64_LUNA_ANIMSTATE,"PlayAnimation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"PushAnimation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetBuild"},
  {SJ_WIN64_LUNA_ANIMSTATE,"BuildHasSymbol"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetBank"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetBankAndPlayAnimation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetLayer"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetLayer"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetScale"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetDepthTestEnabled"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetDepthWriteEnabled"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetDepthBias"},
  {SJ_WIN64_LUNA_ANIMSTATE,"Hide"},
  {SJ_WIN64_LUNA_ANIMSTATE,"Show"},
  {SJ_WIN64_LUNA_ANIMSTATE,"HideSymbol"},
  {SJ_WIN64_LUNA_ANIMSTATE,"ShowSymbol"},
  {SJ_WIN64_LUNA_ANIMSTATE,"Pause"},
  {SJ_WIN64_LUNA_ANIMSTATE,"Resume"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetPercent"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetHue"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetSaturation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetBrightness"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetTime"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetFrame"},
  {SJ_WIN64_LUNA_ANIMSTATE,"ClearAllOverrideSymbols"},
  {SJ_WIN64_LUNA_ANIMSTATE,"ClearOverrideSymbol"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetFinalOffset"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetSortOrder"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetSortOrder"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetOrientation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"ClearBloomEffectHandle"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetBloomEffectHandle"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetHaunted"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetLightOverride"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetFloatParams"},
  {SJ_WIN64_LUNA_ANIMSTATE,"UsePointFiltering"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetCurrentAnimationHash"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetBankHash"},
  {SJ_WIN64_LUNA_ANIMSTATE,"MakeFacingDirty"},
  {SJ_WIN64_LUNA_NETWORK,"GetNetworkID"},
  {SJ_WIN64_LUNA_NETWORK,"GetPlayerAge"},
  {SJ_WIN64_LUNA_MAP,"GetTile"},
  {SJ_WIN64_LUNA_MAP,"GetTileAtPoint"},
  {SJ_WIN64_LUNA_MAP,"IsVisualGroundAtPoint"},
  {SJ_WIN64_LUNA_SIM,"GetTick"},
  {SJ_WIN64_LUNA_SIM,"GetStaticTick"},
  {SJ_WIN64_LUNA_SIM,"GetStep"},
  {SJ_WIN64_LUNA_SIM,"GetTickTime"},
  {SJ_WIN64_LUNA_SIM,"GetNumberOfEntities"},
  {SJ_WIN64_LUNA_SIM,"GetTimeScale"},
  {SJ_WIN64_LUNA_SIM,"GetAmbientColour"},
  {SJ_WIN64_LUNA_NETPROXY,"GetIsServer"},
  {SJ_WIN64_LUNA_NETPROXY,"GetIsMasterSimulation"},
  {SJ_WIN64_LUNA_NETPROXY,"GetIsClient"},
  {SJ_WIN64_LUNA_NETPROXY,"IsDedicated"},
  {SJ_WIN64_LUNA_NETPROXY,"GetIsHosting"},
  {SJ_WIN64_LUNA_NETPROXY,"GetPVPEnabled"},
  {SJ_WIN64_LUNA_NETPROXY,"GetServerIsDedicated"},
  {SJ_WIN64_LUNA_NETPROXY,"GetServerIsClientHosted"},
  {SJ_WIN64_LUNA_NETPROXY,"GetServerMaxPlayers"},
  {SJ_WIN64_LUNA_LIGHT,"Enable"},
  {SJ_WIN64_LUNA_LIGHT,"IsEnabled"},
  {SJ_WIN64_LUNA_LIGHT,"SetRadius"},
  {SJ_WIN64_LUNA_LIGHT,"GetRadius"},
  {SJ_WIN64_LUNA_LIGHT,"SetFalloff"},
  {SJ_WIN64_LUNA_LIGHT,"GetFalloff"},
  {SJ_WIN64_LUNA_LIGHT,"SetIntensity"},
  {SJ_WIN64_LUNA_LIGHT,"GetIntensity"},
  {SJ_WIN64_LUNA_LIGHT,"SetColour"},
  {SJ_WIN64_LUNA_LIGHT,"EnableClientModulation"},
  {SJ_WIN64_LUNA_LIGHTW,"IsInLight"},
  {SJ_WIN64_LUNA_LIGHTW,"GetTimeInLight"},
  {SJ_WIN64_LUNA_LIGHTW,"GetTimeInDark"},
  {SJ_WIN64_LUNA_LIGHTW,"GetLightValue"},
  {SJ_WIN64_LUNA_DYNSHAD,"SetSize"},
  {SJ_WIN64_LUNA_DYNSHAD,"Enable"},
  {SJ_WIN64_LUNA_MINIMAP,"SetIcon"},
  {SJ_WIN64_LUNA_MINIMAP,"SetPriority"},
  {SJ_WIN64_LUNA_MINIMAP,"SetEnabled"},
  {SJ_WIN64_LUNA_SOUND,"KillSound"},
  {SJ_WIN64_LUNA_SOUND,"KillAllSounds"},
  {SJ_WIN64_LUNA_SOUND,"PlaySound"},
  {SJ_WIN64_LUNA_SOUND,"SetVolume"},
  {SJ_WIN64_LUNA_SOUND,"PlayingSound"},
  {SJ_WIN64_LUNA_SOUND,"SetMute"},
  {SJ_WIN64_LUNA_FOLLOWER,"SetOffset"},
  {SJ_WIN64_LUNA_FOLLOWER,"StopFollowing"},
  {SJ_WIN64_LUNA_FOLLOWER,"IsFollowing"},
  {SJ_WIN64_LUNA_NV_FLOAT,"set_local"},
  {SJ_WIN64_LUNA_NV_FLOAT,"set"},
  {SJ_WIN64_LUNA_NV_FLOAT,"value"},
  {SJ_WIN64_LUNA_NV_BYTE,"set_local"},
  {SJ_WIN64_LUNA_NV_BYTE,"set"},
  {SJ_WIN64_LUNA_NV_BYTE,"value"},
  {SJ_WIN64_LUNA_NV_SHORTINT,"set_local"},
  {SJ_WIN64_LUNA_NV_SHORTINT,"set"},
  {SJ_WIN64_LUNA_NV_SHORTINT,"value"},
  {SJ_WIN64_LUNA_NV_USHORTINT,"set_local"},
  {SJ_WIN64_LUNA_NV_USHORTINT,"set"},
  {SJ_WIN64_LUNA_NV_USHORTINT,"value"},
  {SJ_WIN64_LUNA_NV_INT,"set_local"},
  {SJ_WIN64_LUNA_NV_INT,"set"},
  {SJ_WIN64_LUNA_NV_INT,"value"},
  {SJ_WIN64_LUNA_NV_UINT,"set_local"},
  {SJ_WIN64_LUNA_NV_UINT,"set"},
  {SJ_WIN64_LUNA_NV_UINT,"value"},
  {SJ_WIN64_LUNA_NV_BOOL,"set_local"},
  {SJ_WIN64_LUNA_NV_BOOL,"set"},
  {SJ_WIN64_LUNA_NV_BOOL,"value"},
  {SJ_WIN64_LUNA_NV_HASH,"set_local"},
  {SJ_WIN64_LUNA_NV_HASH,"set"},
  {SJ_WIN64_LUNA_NV_HASH,"value"},
  {SJ_WIN64_LUNA_NV_TINYBYTE,"set_local"},
  {SJ_WIN64_LUNA_NV_TINYBYTE,"set"},
  {SJ_WIN64_LUNA_NV_TINYBYTE,"value"},
  {SJ_WIN64_LUNA_NV_SMALLBYTE,"set_local"},
  {SJ_WIN64_LUNA_NV_SMALLBYTE,"set"},
  {SJ_WIN64_LUNA_NV_SMALLBYTE,"value"},
  {SJ_WIN64_LUNA_LIGHTW,"SetLightThresh"},
  {SJ_WIN64_LUNA_LIGHTW,"SetDarkThresh"},
  {SJ_WIN64_LUNA_LIGHTW,"SetMinLightThresh"},
  {SJ_WIN64_LUNA_LIGHT,"GetCalculatedRadius"},
  {SJ_WIN64_LUNA_LIGHT,"GetColour"},
  {SJ_WIN64_LUNA_LIGHT,"SetDisableOnSceneRemoval"},
  {SJ_WIN64_LUNA_LIGHT,"GetDisableOnSceneRemoval"},
  {SJ_WIN64_LUNA_MINIMAP,"SetCanUseCache"},
  {SJ_WIN64_LUNA_MINIMAP,"SetIsProxy"},
  {SJ_WIN64_LUNA_MINIMAP,"SetAlwaysOutsideVRS"},
  {SJ_WIN64_LUNA_MINIMAP,"GetAlwaysOutsideVRS"},
  {SJ_WIN64_LUNA_SOUND,"OverrideVolumeMultiplier"},
  {SJ_WIN64_LUNA_GCREEP,"OnCreep"},
  {SJ_WIN64_LUNA_ROADMGR,"IsOnRoad"},
  {SJ_WIN64_LUNA_PATHFINDER,"HasWall"},
  {SJ_WIN64_LUNA_PATHFINDER,"GetSearchStatus"},
  {SJ_WIN64_LUNA_PATHFINDER,"KillSearch"},
  {SJ_WIN64_LUNA_MAP,"IsNotValidGroundAtPoint"},
  {SJ_WIN64_LUNA_MAP,"GetNodeIdAtPoint"},
  {SJ_WIN64_LUNA_MAP,"GetTileNodeId"},
  {SJ_WIN64_LUNA_MAP,"GetIslandAtPoint"},
  {SJ_WIN64_LUNA_NETWORK,"GetUserFlags"},
  {SJ_WIN64_LUNA_NETWORK,"IsServerAdmin"},
  {SJ_WIN64_LUNA_NETWORK,"IsConsecutiveMatch"},
  {SJ_WIN64_LUNA_NETWORK,"IsPlayingWithFriends"},
  {SJ_WIN64_LUNA_NETWORK,"IsBorrowed"},
  {SJ_WIN64_LUNA_ENTITY,"HasAnyTag"},
  {SJ_WIN64_LUNA_ENTITY,"HasAllTags"},
  {SJ_WIN64_LUNA_TRANSFORM,"SetIsOnPlatform"},
  {SJ_WIN64_LUNA_PHYSICS,"IsPassable"},
  {SJ_WIN64_LUNA_PHYSICS,"CheckGridOffset"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetInheritsSortKey"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetInheritsSortKey"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetHue"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetSaturation"},
  {SJ_WIN64_LUNA_ANIMSTATE,"GetBrightness"},
  {SJ_WIN64_LUNA_ANIMSTATE,"OverrideShade"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetErosionParams"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetHatOffset"},
  {SJ_WIN64_LUNA_SOUND,"SetParameter"},
  {SJ_WIN64_LUNA_ANIMSTATE,"SetClientsideBuildOverride"},
  {SJ_WIN64_LUNA_ENTITY,"Retire"},
  {SJ_WIN64_LUNA_ENTITY,"SetParent"},
  {SJ_WIN64_LUNA_NV_ENTITY,"set"},
  {SJ_WIN64_LUNA_NV_ENTITY,"set_local"},
  {SJ_WIN64_LUNA_SIM,"CreateEntity"},
  {SJ_WIN64_LUNA_MAP,"GetTileCenterPoint"},
  {SJ_WIN64_LUNA_MAP,"TileVisited"},
  {SJ_WIN64_LUNA_PATHFINDER,"HasStaticHoppablePlatform"},
  {SJ_WIN64_LUNA_PATHFINDER,"AddWall"},
  {SJ_WIN64_LUNA_PATHFINDER,"RemoveWall"},
  {SJ_WIN64_LUNA_ENTITY,"SetSelected"},
  {SJ_WIN64_LUNA_ENTITY,"CanPredictMovement"},
  {SJ_WIN64_LUNA_MAP,"GetTileCoordsAtPoint"},
  {SJ_WIN64_LUNA_MAP,"GetTileXYAtPoint"},
  {SJ_WIN64_LUNA_SIM,"GetRealTime"},
  {SJ_WIN64_LUNA_PHYSICS,"ClearLocalCollisionMask"},
  {SJ_WIN64_LUNA_PHYSICS,"SetLocalCollisionMask"},
  {SJ_WIN64_LUNA_PATHFINDER,"GetPathTileIndexFromPoint"},
  {SJ_WIN64_LUNA_MAP,"GetSize"},
  {SJ_WIN64_LUNA_MAP,"GetWorldSize"},
};
FL_GLOBAL uint64_t fl_direct_usage[sizeof(fl_method)/sizeof(fl_method[0])];
static int fl_map_direct(void) {
    int count=0;
    memset(fl_map,0,sizeof(fl_map));
    for(unsigned j=1;j<sizeof(fl_method)/sizeof(fl_method[0]);j++) {
        unsigned idx=fl_method[j].cls;
        const char *name=fl_method[j].name;
        /* Upstream excludes SetParent because it can reenter the VM. Use Opt 13. */
        if(idx==SJ_WIN64_LUNA_ENTITY && !strcmp(name,"SetParent")) continue;
        uintptr_t start=g_srv_rvas->luna[idx].reg_table_rva;
        if(!start) continue;
        uintptr_t r=sj_win64_find_luna_reg_rva(g_srv_base,start,name);
        if(!r || !fl_reg_valid(idx,g_srv_base+r)) continue;
        size_t k=(r-start)/sizeof(SjLunaReg);
        if(k>=1024 || fl_map[idx][k]) continue;
        fl_map[idx][k]=(uint16_t)j;
        count++;
    }
    return count;
}
static inline int fl_number(cTValue *v) {return tvisnum(v) && isfinite(numV(v));}
static inline int fl_i32(cTValue *v) {return fl_number(v) && numV(v)>=-2147483648. && numV(v)<=2147483647.;}
static inline int fl_text(cTValue *v) {
    return tvisstr(v) && !memchr(strVdata(v),0,strV(v)->len);
}
static inline int fl_try_direct(lua_State *L,int idx,uintptr_t reg_rva,void *obj) {
    unsigned k=(unsigned)((reg_rva-g_srv_rvas->luna[idx].reg_table_rva)/sizeof(SjLunaReg));
    if(k>=1024) return -1;
    unsigned id=fl_map[idx][k];
    if(!id) return -1;
    TValue *b=L->base;
    int n=(int)(L->top-b);
    double out[3]={0.,0.,0.};
    int result;
    switch(id) {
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
        if(fl_tag_index && tvisstr(b+1)){
          const GCstr *text=strV(b+1);
          uint32_t hash;
          if(!fl_checked_tag_hash(text->hash,strdata(text),text->len,&hash))return -1;
          result=sj_srv_dir_ent_has_tag(obj,hash);
        } else {
          if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
          result=sj_srv_dir_ent_has_tag(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        }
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
        if(!fl_text((b+1))) return -1;
        result=sj_srv_dir_ent_remove_tag(obj,sj_srv_gcstr_klei_hash(strV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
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
      case 161: /* NV_FLOAT:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_float_set_local(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 162: /* NV_FLOAT:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_float_set(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 163: /* NV_FLOAT:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_float_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 164: /* NV_BYTE:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 165: /* NV_BYTE:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 166: /* NV_BYTE:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u8_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 167: /* NV_SHORTINT:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 168: /* NV_SHORTINT:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 169: /* NV_SHORTINT:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_s16_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 170: /* NV_USHORTINT:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 171: /* NV_USHORTINT:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u16_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 172: /* NV_USHORTINT:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u16_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 173: /* NV_INT:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set_local(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 174: /* NV_INT:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 175: /* NV_INT:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_s32_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 176: /* NV_UINT:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number(b+1) || numV(b+1)<0 || numV(b+1)>4294967295.) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set_local(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 177: /* NV_UINT:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_number(b+1) || numV(b+1)<0 || numV(b+1)>4294967295.) return -1;
        if(!fl_number((b+1))) return -1;
        result=sj_srv_dir_nv_u32_set(obj,numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 178: /* NV_UINT:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u32_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 179: /* NV_BOOL:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_nv_bool_set_local(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 180: /* NV_BOOL:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!tvisbool((b+1))) return -1;
        result=sj_srv_dir_nv_bool_set(obj,tvistrue((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 181: /* NV_BOOL:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_bool_val(obj);
        if(result<0) return -1;
        setboolV(b,result!=0);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 182: /* NV_HASH:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        result=sj_srv_dir_nv_hash_set_local(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 183: /* NV_HASH:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_text((b+1)) && !(fl_number((b+1)) && numV((b+1))>=0. && numV((b+1))<=4294967295.)) return -1;
        result=sj_srv_dir_nv_hash_set(obj,(tvisstr((b+1))?sj_srv_gcstr_klei_hash(strV((b+1))):(uint32_t)numV((b+1))));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 184: /* NV_HASH:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u32_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 185: /* NV_TINYBYTE:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 186: /* NV_TINYBYTE:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 187: /* NV_TINYBYTE:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u8_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
      case 188: /* NV_SMALLBYTE:set_local */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set_local(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 189: /* NV_SMALLBYTE:set */
        if(n!=2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(!fl_i32((b+1))) return -1;
        result=sj_srv_dir_nv_u8_set(obj,(int32_t)numV((b+1)));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 190: /* NV_SMALLBYTE:value */
        if(n!=1) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        result=sj_srv_dir_nv_u8_val(obj,out);
        if(result<0) return -1;
        if(result==0) setnilV(b); else setnumV(b,out[0]);
        L->top=b+1;
        fl_direct_usage[id]++; return 1;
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
      case 234: /* NV_ENTITY:set */
        if(n<1 || n>2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
        if(n>1 && !tvisnil((b+1)) && !fl_text((b+1))) return -1;
        result=sj_srv_dir_nv_ent_set_nil_r28(obj,(n>1 && tvisstr((b+1)) ? strVdata((b+1)) : NULL));
        if(result<0) return -1;
        fl_direct_usage[id]++; return 0;
      case 235: /* NV_ENTITY:set_local */
        if(n<1 || n>2) return -1;
        if(!(fl_flags&FL_NV) || *(const uintptr_t*)obj!=g_srv_base+g_srv_rvas->luna[idx].vtbl_rva) return -1;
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
      default: return -1;
    }
}
