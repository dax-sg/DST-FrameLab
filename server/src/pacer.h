/* Fixed update pacing adapted from StarveJIT sj_fixed_update_pace (MIT,
 * copyright 2026 f1sherb0y and contributors). Win64 changes:
 * retain exact normal dt, operate only at 1x, keep measured debt, track
 * discarded time independently, bypass all paused/reset/special steps.
 */
#pragma once
#define FL_TICK (1.0f/30.0f)
#define FL_BUFFER (8.0*(double)FL_TICK)
typedef struct FlPacer {
    const void *last;
    double backlog;
    double discarded;
    double cancelled;
    uint64_t throttled,drained,bypassed;
} FlPacer;
static void fl_reset_pace(FlPacer *p,const void *sim) {
    p->last=sim;
    p->cancelled+=p->backlog;
    p->backlog=0;
}
static float fl_pace(FlPacer *p,const void *sim,float dt,float scale,
                     float logic_acc,float static_acc,int bypass) {
    if (sim!=p->last) fl_reset_pace(p,sim);
    if (bypass || !sim || scale!=1.f || !(dt>0.f && dt<1e6f) ||
        !(logic_acc>=0.f && logic_acc<FL_TICK && static_acc>=0.f && static_acc<FL_TICK)) {
        fl_reset_pace(p,sim);
        ++p->bypassed;
        return dt;
    }
    /* Match the existing outer cap before accounting. Upstream's single-frame
       reset flag has already been checked by the caller without consuming it. */
    float incoming=dt<4.f*FL_TICK?dt:4.f*FL_TICK;
    double available=p->backlog+(double)incoming;
    float step=available>(double)FL_TICK?FL_TICK:(float)available;
    /* Both accumulators are single precision. Avoid a rounded-up second tick. */
    float acc=logic_acc>static_acc?logic_acc:static_acc;
    if (acc+step>=2.f*FL_TICK) step=FL_TICK-1.e-7f;
    if (step<incoming) ++p->throttled;
    else if (step>incoming) ++p->drained;
    p->backlog=available-step;
    if (p->backlog<0.) p->backlog=0.;
    if (p->backlog>FL_BUFFER) {
        p->discarded+=p->backlog-FL_BUFFER;
        p->backlog=FL_BUFFER;
    }
    return step;
}
