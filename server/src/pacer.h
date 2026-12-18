/* Fixed update pacing adapted from StarveJIT sj_fixed_update_pace (MIT,
 * copyright 2026 f1sherb0y and contributors). Win64 changes:
 * Retain short-spike smoothing and yield to the native fixed-step loop
 * under sustained load. Never change Bullet substeps or tick duration.
 */
#pragma once
#define FL_TICK (1.0f/30.0f)
#define FL_BUFFER (2.0*(double)FL_TICK)
#define FL_STOCK_CAP (4.f*FL_TICK)
typedef struct FlPacer {
    const void *last;
    double backlog;
    double discarded;
    double cancelled;
    uint64_t throttled,drained,bypassed;
    unsigned stalled,catching_up,stable;
    uint64_t recoveries;
    double capped;
} FlPacer;
static void fl_reset_pace(FlPacer *p,const void *sim) {
    p->last=sim;
    p->cancelled+=p->backlog;
    p->backlog=0;
    p->stalled=p->catching_up=p->stable=0;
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
    const float incoming=dt<FL_STOCK_CAP?dt:FL_STOCK_CAP;
    p->capped+=(double)dt-incoming;
    const double available=p->backlog+(double)incoming;
    if (!p->catching_up) {
        /* A single late frame is cheap to absorb. If the next calls cannot
           pay it back, do not build up an unserviceable queue at <=30 Hz. */
        p->stalled=incoming>=FL_TICK && available>FL_TICK+1.e-7 ? p->stalled+1 : 0;
        if (available>FL_TICK+FL_BUFFER || p->stalled>=3) {
            p->catching_up=1;
            p->stalled=0;
            ++p->recoveries;
        }
    }
    double limit=FL_TICK;
    if (p->catching_up) {
        /* Pass the incoming time through and repay at most one additional
           tick per call. The stock cap still applies, even at full debt. */
        limit=(double)incoming+FL_TICK;
        if (limit>FL_STOCK_CAP) limit=FL_STOCK_CAP;
    }
    float step=(float)(available<limit?available:limit);
    if ((double)step>available || (double)step>limit) step=nextafterf(step,0.f);
    if (!p->catching_up) {
        /* Both accumulators are single precision. Avoid a rounded-up second tick. */
        const float acc=logic_acc>static_acc?logic_acc:static_acc;
        if (acc+step>=2.f*FL_TICK) step=FL_TICK-1.e-7f;
    }
    if (step<incoming) ++p->throttled;
    else if (step>incoming) ++p->drained;
    p->backlog=available-step;
    if (p->catching_up) {
        p->stable=incoming<=FL_TICK && p->backlog<1.e-7 ? p->stable+1 : 0;
        if (p->stable>=4) p->catching_up=p->stable=0;
    }
    return step;
}
