#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "features.h"
#include "revision.h"
#ifdef __cplusplus
extern "C" {
#endif
/* The same stable keys are consumed on demand by framelab_health.lua.
   All writes happen on the owner thread before publication. No per-frame
   dispatch, allocation or logging is added to any simulation or draw call. */
enum FlModuleId {
    FLM_CLOCK, FLM_PHYSICS, FLM_MATH, FLM_ENTITY, FLM_SPATIAL, FLM_VM,
    FLM_ARCHIVE, FLM_ANIMATION, FLM_PROXY, FLM_REPLICA, FLM_PACING,
    FLM_RENDER, FLM_PUBLISH, FLM_COUNT
};
enum FlModuleState { FLM_OFF, FLM_READY, FLM_PARTIAL, FLM_REJECTED, FLM_YIELD };
typedef struct {
    uint64_t ticks;
    int state, calls, hooks, error;
} FlModuleSample;
typedef struct {
    FlModuleSample samples[FLM_COUNT];
    int requested;
    unsigned rounds;
    bool staging;
} FlModules;
typedef struct {
    int mask;
    int (*start)(int flags, int client);
    int client_only;
} FlModuleStep;
typedef int64_t (*FlTimeFn)(void);
enum { FLM_BASE=1300, FLM_STRIDE=5, FLM_LOAD_BASE=1400, FLM_QUERY_MAX=1459 };
typedef int (*FlStartModule)(int flags,int client);
typedef struct {
    FlStartModule start[FLM_PUBLISH];
    int client;
    int independent_render;
    int *features;
    const int *sites;
    FlTimeFn now;
} FlPipeline;
int fl_stage_pipeline(FlModules *state,const FlPipeline *pipeline);
int fl_run_modules(FlModules *state, const FlModuleStep *steps, int count,
                   int *features, int client, const int *staged, FlTimeFn now);
double fl_module_read(const FlModules *state, int id, double ms_per_tick);
void fl_module_yield(FlModules *state, enum FlModuleId which);
int fl_failed_group(int error);
int fl_valid_features(int flags);
void fl_module_abort(FlModules *state, int reason);
void fl_module_publish(FlModules *state, int ok, uint64_t ticks);
#ifdef __cplusplus
}
#endif
