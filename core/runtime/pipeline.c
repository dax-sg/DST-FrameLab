#include "modules.h"
/* The role adapter supplies only functions and the current transaction.
   Never retain its addresses. The order and feature masks live here, once. */
static const struct {int mask,client_only;} rules[]={
    [FLM_CLOCK]={0,0},
    [FLM_PHYSICS]={255|FL_DEFER|FL_DESER|FL_SLAB,0},
    [FLM_MATH]={FL_MATH,0},
    [FLM_ENTITY]={FL_ENT,0},
    [FLM_SPATIAL]={FL_SPATIAL,0},
    [FLM_VM]={FL_LUNA|FL_DIRECT,0},
    [FLM_ARCHIVE]={FL_ZIP,0},
    [FLM_ANIMATION]={FL_ANIM,0},
    [FLM_PROXY]={FL_PROXY,0},
    [FLM_REPLICA]={FL_NET|FL_NV|FL_VIS,0},
    [FLM_PACING]={0,1},
    [FLM_RENDER]={FL_BLOOM|FL_UNIFORM,1},
};
_Static_assert(sizeof(rules)/sizeof(rules[0])==FLM_PUBLISH,"unregistered startup stage");
int fl_stage_pipeline(FlModules *state,const FlPipeline *p) {
    if(!p || !p->features || !fl_valid_features(*p->features) ||
       (p->client!=0 && p->client!=1))return -5;
    FlModuleStep steps[FLM_PUBLISH];
    for(unsigned i=0;i<FLM_PUBLISH;i++){
        steps[i]=(FlModuleStep){rules[i].mask,p->start[i],rules[i].client_only};
    }
    if(p->independent_render && p->client)steps[FLM_RENDER].mask=0;
    return fl_run_modules(state,steps,FLM_PUBLISH,p->features,p->client,p->sites,p->now);
}
