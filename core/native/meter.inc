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
/* Modes 1/2 may trim unused headroom only. Keep every requested Bullet
 * substep, including catch-up, fast-forward, host and predicted worlds.
 * Never write the world's time accumulator or scale either time argument. */
static int fl_limit_steps(int mode,void *world,float dt,int max_steps,float fixed_dt,int client,int remote) {
    int limit;
    float carry;
    if ((mode!=1 && mode!=2) || !world || !(dt>0.f && dt<=1.f/30.f) || max_steps<=0)
        return max_steps;
    if (fixed_dt>0.0166f && fixed_dt<0.0168f) limit=2;
    else if (fixed_dt>0.0332f && fixed_dt<0.0335f) limit=1;
    else return max_steps;
    if (mode==2) {
        if (client && (max_steps<4 || limit!=2)) return max_steps;
        if (!client || remote) limit=1;
    }
    if (limit>=max_steps) return max_steps;
    memcpy(&carry,(const uint8_t *)world+0x170,sizeof carry);
    if (!(carry>=0.f && carry<fixed_dt) ||
        !((double)carry+(double)dt <= (double)limit*(double)fixed_dt))
        return max_steps;
    return limit;
}
static int fl_step(void *world,float dt,int max_steps,float fixed_dt) {
    int before=max_steps;
    if (fl_cap) max_steps=fl_limit_steps(fl_cap,world,dt,max_steps,fixed_dt,fl_context.process.client,
                                      fl_context.process.client && fl_cap==2 && sj_srv_is_pure_client());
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
    g_srv_rvas=client?&g_sj_win64_rvas_cli_active:&g_sj_win64_rvas_srv_active;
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
