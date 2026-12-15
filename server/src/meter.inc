/* All samples are monotonically accumulated on the simulation thread.
 * A Bullet return value is requested substeps, not necessarily steps performed.
 */
static double fl_ms_per_count;
static int64_t fl_now(void) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}
typedef int (*FlStep)(void*,float,int,float);
static FlStep fl_orig_step;
static int64_t fl_phys_counts;
static uint64_t fl_calls,fl_requested,fl_executed,fl_changed,fl_dropped,fl_multi,fl_over,fl_fixed60,fl_fixed30;
static double fl_dt,fl_max_dt;
static int fl_cap;
/* Mode 2 follows StarveJIT's per-role cap. It may reduce motion accuracy on
 * a 30Hz dedicated server with 60Hz physics. It requires explicit opt-in. */
static int fl_limit_steps(int mode,void *world,float dt,int max_steps,float fixed_dt,int client,int remote) {
    if (!mode || !world || !(dt>=0) || max_steps<=0 || !(fixed_dt>0)) return max_steps;
    if (mode==1) {
        int limit=(fixed_dt>0.0166f && fixed_dt<0.0168f)?2:
                  ((fixed_dt>0.0332f && fixed_dt<0.0335f)?1:0);
        if (limit && max_steps>limit) max_steps=limit;
    } else if (mode==2 && (!client || (max_steps>=4 && fixed_dt<0.02f))) {
        int limit=client && !remote ? 2 : 1;
        float *acc=(float *)((uint8_t *)world+0x170);
        if (*acc>fixed_dt) *acc=fixed_dt;
        if (max_steps>limit) max_steps=limit;
    }
    return max_steps;
}
static int fl_step(void *world,float dt,int max_steps,float fixed_dt) {
    int before=max_steps;
    if (fl_cap) max_steps=fl_limit_steps(fl_cap,world,dt,max_steps,fixed_dt,fl_client,
                                      fl_client && fl_cap==2 && sj_srv_is_pure_client());
    int64_t t0=fl_now();
    int steps=fl_orig_step(world,dt,max_steps,fixed_dt);
    int64_t elapsed=fl_now()-t0;
    fl_phys_counts+=elapsed;
    fl_calls++;
    fl_dt+=dt;
    if (dt>fl_max_dt) fl_max_dt=dt;
    if (elapsed*fl_ms_per_count>(1000./30.)) ++fl_over;
    if (fixed_dt>0.0166f && fixed_dt<0.0168f) ++fl_fixed60;
    if (fixed_dt>0.0332f && fixed_dt<0.0335f) ++fl_fixed30;
    if (steps>0) {
        int done=max_steps>0 && max_steps<steps?max_steps:steps;
        int old=before>0 && before<steps?before:steps;
        fl_requested+=steps;
        fl_executed+=done;
        if (done>1) ++fl_multi;
        if (old>done) { fl_changed++;fl_dropped+=old-done; }
    }
    return steps;
}
/* This signature and its vtable slot are mandatory even in meter-only mode.
 * Check them before reading the threaded-physics flag or walking Lua tables.
 * The complete plan rechecks the same site before staging it. */
static int fl_meter_signature(void) {
    const uint8_t sig[16]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xec,0x30,0x33};
    return sj_srv_verify_bytes(g_srv_rvas->bullet.step_sim,sig,sizeof(sig),"Bullet::stepSimulation") &&
           sj_srv_verify_vtable_slot(g_srv_rvas->bullet.ddw_vtable,0,g_srv_rvas->bullet.step_sim,
                                     "Bullet::stepSimulation");
}
static int fl_known_game(int client) {
    g_srv_base=(uintptr_t)GetModuleHandleW(NULL);
    g_srv_rvas=client?&g_sj_win64_rvas_cli_765779:&g_sj_win64_rvas_srv_765779;
    if (!fl_map_readable(g_srv_base,g_srv_rvas->access_end)) return -1;
    return fl_meter_signature()?1:-10;
}
static int fl_prepare_meter(void) {
    uintptr_t old=0;
    if (!fl_meter_signature() ||
        !sj_srv_patch_vtable_slot(g_srv_rvas->bullet.ddw_vtable,0,g_srv_rvas->bullet.step_sim,
                                   (uintptr_t)fl_step,&old,"Bullet::stepSimulation")) return 0;
    fl_orig_step=(FlStep)old;
    return 1;
}
