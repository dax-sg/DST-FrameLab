/* One ordered plan for every build. The VM, host clock and the stock
   physics meter are prerequisites. Optional modules can fail separately. */
#include "../runtime/modules.h"
#ifndef FL_V8_LINK
#include "../runtime/modules.c"
#include "../runtime/pipeline.c"
#endif
static int fl_patches;
static FlModules fl_modules;
#include "clock.inc"
#include "physics.inc"
#include "math.inc"
#include "entities.inc"
#include "spatial.inc"
#include "methods.inc"
#include "archive.inc"
#include "animation.inc"
#include "proxy.inc"
#include "replication.inc"
#include "render.inc"
#include "pacing.inc"
static int fl_plan_all(int flags) {
#if FL_ROLE_CLIENT
    fl_context.process.compat&=~(FL_COMPAT_DRAW|FL_COMPAT_SHADER|FL_COMPAT_BLOOM);
    if (g_srv_rvas && g_srv_rvas->is_client && fl_wild_resident())
        fl_context.process.compat|=FL_COMPAT_WILD|FL_COMPAT_WILD_DLL;
    fl_scene_pose=0;
#else
    fl_em_site=NULL;
#endif
    fl_context.process.flags=flags;
    if (!fl_valid_features(flags)) return -5;
    const int client=g_srv_rvas->is_client;
    const FlPipeline pipeline={
        .start={
            [FLM_CLOCK]=fl_start_clock,
            [FLM_PHYSICS]=fl_start_physics,
            [FLM_MATH]=fl_start_math,
            [FLM_ENTITY]=fl_start_entities,
            [FLM_SPATIAL]=fl_start_spatial,
            [FLM_VM]=fl_start_methods,
            [FLM_ARCHIVE]=fl_start_archive,
            [FLM_ANIMATION]=fl_start_animation,
            [FLM_PROXY]=fl_start_proxy,
            [FLM_REPLICA]=fl_start_replication,
            [FLM_PACING]=fl_start_pacing,
            [FLM_RENDER]=fl_start_render,
        },
        .client=client,
#if FL_ROLE_CLIENT
        .independent_render=r3_selected,
#endif
        .features=&fl_context.process.flags,.sites=&fl_count,.now=fl_now
    };
    const int result=fl_stage_pipeline(&fl_modules,&pipeline);
    if (result!=1) return result;
#if FL_ROLE_CLIENT
    if (client && (fl_context.process.compat&FL_COMPAT_WILD)) fl_module_yield(&fl_modules,FLM_RENDER);
    else if (client && ((flags&~fl_context.process.flags)&(FL_BLOOM|FL_UNIFORM)))
        fl_modules.samples[FLM_RENDER].state=FLM_PARTIAL;
#endif
    fl_patches=fl_count;
    return 1;
}

#if !FL_ROLE_CLIENT
#define FL_PLAN_SERVER 1
#endif
#include "../../profiles/plan_retry.inc"
