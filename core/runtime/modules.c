#include "modules.h"

int fl_failed_group(int error) {
    int rejected;
    switch(error) {
    case -11:rejected=1;break;
    case -12:return 2;
    case -13:return 4;
    case -14:return 8;
    case -15:rejected=16;break;
    case -16:return 64;
    case -17:return 128;
    case -20:return FL_DEFER;
    case -21:return FL_DESER;
    case -22:return FL_SLAB;
    case -23:return FL_MATH;
    case -24:case -25:return FL_ENT;
    case -26:rejected=FL_SPATIAL;break;
    case -27:return FL_CACHE;
    case -9:case -28:rejected=FL_LUNA;break;
    case -29:case -45:return FL_DIRECT;
    case -30:return FL_ZIP;
    case -31:return FL_ANIM;
    case -32:return FL_PROXY;
    case -33:case -34:rejected=FL_NET;break;
    case -35:return FL_NV;
    case -36:return FL_VIS;
    case -38:return FL_VIS|FL_FIFO;
    case -39:return FL_FIFO;
    case -40:return FL_BLOOM;
    case -41:return FL_UNIFORM;
    default:return 0;
    }
    /* Closing over a finite bit mask cannot loop forever. FL_FIFO may be
       selected independently but yields on a failed replication plan. */
    static const struct { int parent, dependents; } faults[]={
        {1, 64|256},
        {16, 32},
        {32, FL_CACHE},
        {FL_SPATIAL, FL_CACHE},
        {FL_LUNA, FL_DIRECT},
        {FL_NET, FL_VIS|FL_FIFO},
    };
    int old;
    do {
        old=rejected;
        for (size_t i=0;i<sizeof(faults)/sizeof(faults[0]);++i)
            if (rejected & faults[i].parent) rejected|=faults[i].dependents;
    } while (old!=rejected);
    return rejected;
}
int fl_valid_features(int flags) {
    return flags>=0 && !(flags & ~FL_ALL) && (!(flags&64) || (flags&1)) &&
           (!(flags&32) || (flags&16)) && (!(flags&FL_DIRECT) || (flags&FL_LUNA));
}

int fl_run_modules(FlModules *state, const FlModuleStep *steps, int count,
                   int *features, int client, const int *staged, FlTimeFn now) {
    if (!state || !steps || !features || !staged || !now ||
        count<=0 || count>FLM_PUBLISH) return -5;
    if (state->staging || state->samples[FLM_PUBLISH].state!=FLM_OFF) return -5;
    for (int i=0;i<count;++i)
        if(!steps[i].start && (client || !steps[i].client_only))return -5;
    state->staging=true;
    if (!state->rounds++) state->requested=*features;
    /* A retry abandons all provisional hooks. Keep elapsed time and the
       reason for failed attempts, never their hook counts. */
    for(int i=0;i<count;++i){
        FlModuleSample *s=&state->samples[i];
        s->hooks=0;
        s->state=s->error ? FLM_REJECTED : FLM_OFF;
    }
    for(int i=0;i<count;++i){
        const FlModuleStep *step=steps+i;
        if (step->client_only && !client) continue;
        FlModuleSample *s=&state->samples[i];
        if (step->mask && !(step->mask & *features)) {
            if (state->requested & step->mask) s->state=FLM_REJECTED;
            continue;
        }
        const int before=*staged;
        const int64_t start=now();
        const int code=step->start(*features,client);
        const int64_t end=now();
        if (end>start) s->ticks+=(uint64_t)(end-start);
        ++s->calls;
        if (code!=1) {
            s->error=code; s->state=FLM_REJECTED;
            state->staging=false;
            return code;
        }
        s->hooks=*staged-before;
        s->state=s->error || (step->mask && (state->requested & step->mask & ~*features)) ?
                 FLM_PARTIAL : FLM_READY;
    }
    state->staging=false;
    return 1;
}
void fl_module_yield(FlModules *state, enum FlModuleId which){
    if (!state || (unsigned)which>=FLM_PUBLISH) return;
    state->samples[which].hooks=0;
    state->samples[which].state=FLM_YIELD;
}
void fl_module_abort(FlModules *state,int reason){
    if(!state || state->staging)return;
    /* A failed listener registration has no publish attempt. Its staged
       hooks are just as unusable as a failed commit. Preserve first fault. */
    FlModuleSample *pub=&state->samples[FLM_PUBLISH];
    if(pub->state==FLM_READY)return;
    pub->state=FLM_REJECTED;
    if(!pub->error)pub->error=reason;
    for(int i=0;i<FLM_PUBLISH;++i){
        FlModuleSample *s=&state->samples[i];
        s->hooks=0;
        if(s->state==FLM_READY || s->state==FLM_PARTIAL)s->state=FLM_REJECTED;
    }
}
void fl_module_publish(FlModules *state,int ok,uint64_t ticks){
    if(!state || state->staging)return;
    FlModuleSample *s=&state->samples[FLM_PUBLISH];
    if(s->state!=FLM_OFF)return;
    s->ticks+=ticks; ++s->calls;
    if(ok)s->state=FLM_READY;
    else fl_module_abort(state,-18);
}
double fl_module_read(const FlModules *state,int id,double ms_per_tick){
    if(id==FL_REVISION_KEY)return FL_REVISION;
    if(!state)return -1;
    if(id==FLM_BASE)return FLM_COUNT;
    if(id==FLM_BASE+1)return state->rounds;
    if(id<FLM_BASE+2 || id>FLM_QUERY_MAX)return -1;
    int n=id-(FLM_BASE+2);
    if(n<0 || n>=FLM_COUNT*FLM_STRIDE)return -1;
    const FlModuleSample *s=state->samples+n/FLM_STRIDE;
    switch(n%FLM_STRIDE){
        case 0:return s->state;
        case 1:return s->ticks*ms_per_tick;
        case 2:return s->hooks;
        case 3:return s->calls;
        default:return s->error;
    }
}
