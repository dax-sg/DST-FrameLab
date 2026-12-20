#include "pacer.h"
typedef uint8_t (*FlFixedUpdate)(void*,float,uint8_t);
static FlFixedUpdate fl_orig_update;
static FlPacer fl_pacer;
static int fl_pacing;
static uint64_t fl_updates,fl_ticks,fl_ticks_static,fl_bursts,fl_extra,fl_slow,fl_static_bursts;
static int64_t fl_update_time,fl_max_update;
static uint32_t fl_max_ticks;
static double fl_received,fl_passed;
static uint8_t fl_update(void *sim,float dt,uint8_t mode) {
    uint8_t *s=sim;
    const int remote=g_srv_rvas->is_client && sj_srv_is_pure_client();
    if (!s || remote) {
        fl_reset_pace(&fl_pacer,NULL);
        return fl_orig_update(sim,dt,mode);
    }
    const uint32_t t0=*(const uint32_t*)(s+0x90);
    const uint32_t u0=*(const uint32_t*)(s+0xa0);
    float step=dt;
    if (fl_pacing) {
        const uint8_t *network=*(const uint8_t *const*)(g_srv_base+g_srv_rvas->g_netmgr);
        const int reset=network && network[g_srv_rvas->is_client?0x1938:0x19d0];
        const int pause=s[0x48] || s[0x49] || s[0x4a] || s[0x4d] || s[0x250];
        step=fl_pace(&fl_pacer,sim,dt,*(const float*)(s+0x44),
                     *(const float*)(s+0x238),*(const float*)(s+0x23c),pause||reset);
    }
    const int64_t start=fl_now();
    const uint8_t ok=fl_orig_update(sim,step,mode);
    const int64_t cost=fl_now()-start;
    ++fl_updates;
    fl_update_time+=cost;
    if (cost>fl_max_update) fl_max_update=cost;
    if (cost*fl_ms_per_count>1000./30.) ++fl_slow;
    if (isfinite(dt)) fl_received+=dt;
    if (isfinite(step)) fl_passed+=step;
    /* On the shutdown/error return the owner may already be invalid. */
    if (ok) {
        const uint32_t n=*(const uint32_t*)(s+0x90)-t0;
        const uint32_t u=*(const uint32_t*)(s+0xa0)-u0;
        if (n<=1024 && u<=1024) {
            fl_ticks+=n;
            fl_ticks_static+=u;
            if (n>1) {++fl_bursts;fl_extra+=n-1;}
            if (u>1) ++fl_static_bursts;
            if (n>fl_max_ticks) fl_max_ticks=n;
        }
    } else fl_reset_pace(&fl_pacer,NULL);
    return ok;
}
static int fl_prepare_timing(void) {
    /* The two Win64 profiles share a fixed-tick layout.
       Validate the fixed tick update, both accumulators and its tick counter. */
    /* Keep the original function entry.
       The sole call in Simulation::Update has the same register arguments on
       both builds. Require the original call and surrounding instructions. */
    static const uint8_t call_server[]={0x41,0x0f,0x28,0xc9,0x44,0x0f,0xb6,0xc7,0x49,0x8b,0xcd,0xe8,0x92,0xea,0xff,0xff,0x84,0xc0,0x0f,0x85};
    static const uint8_t call_client[]={0x41,0x0f,0x28,0xc9,0x44,0x0f,0xb6,0xc7,0x49,0x8b,0xcd,0xe8,0x7c,0xea,0xff,0xff,0x84,0xc0,0x0f,0x85};
    static const uint8_t logic[]={0xf3,0x0f,0x58,0x83,0x38,0x02,0x00,0x00,0x0f,0x2f,0xc6,0xf3,0x0f,0x11,0x83,0x38,0x02,0x00,0x00};
    static const uint8_t stat[]={0xf3,0x0f,0x58,0x83,0x3c,0x02,0x00,0x00,0x0f,0x2f,0xc6,0xf3,0x0f,0x11,0x83,0x3c,0x02,0x00,0x00};
    static const uint8_t inc[]={0xff,0x83,0x90,0x00,0x00,0x00,0x41,0x0f,0x2f,0xf9};
#if FL_GAME_BUILD == 765779
    uintptr_t r=g_srv_rvas->is_client?0x1081d0u:0xfb3a0u;
    const uintptr_t call=g_srv_rvas->is_client?0x10974fu:0xfc909u;
    const uintptr_t tick=g_srv_rvas->is_client?0x4d17a0u:0x459d68u;
#elif FL_GAME_BUILD == 768513
    uintptr_t r=g_srv_rvas->is_client?0x10b9e0u:0xfcd50u;
    const uintptr_t call=g_srv_rvas->is_client?0x10cf5fu:0xfe2b9u;
    const uintptr_t tick=g_srv_rvas->is_client?0x4d6a60u:0x45e108u;
#else
    uintptr_t r=g_srv_rvas->is_client?0x10b9f0u:0xfcd50u;
    const uintptr_t call=g_srv_rvas->is_client?0x10cf6fu:0xfe2b9u;
    const uintptr_t tick=g_srv_rvas->is_client?0x4d6a70u:0x45e0f8u;
#endif
    const uint8_t *signature=g_srv_rvas->is_client?call_client:call_server;
    if (!sj_srv_verify_bytes(r+0x10b,stat,sizeof(stat),"StaticUpdate") ||
        !sj_srv_verify_bytes(r+0x271,logic,sizeof(logic),"LuaUpdate") ||
        !sj_srv_verify_bytes(r+0x390,inc,sizeof(inc),"Tick") ||
        *(const float*)(g_srv_base+tick)!=FL_TICK ||
        !sj_srv_verify_bytes(call-11,signature,sizeof(call_server),"Simulation::Update -> FixedUpdate")) return 0;
    uint8_t *entry=sj_srv_alloc_island_bytes(16);
    if (!entry) return 0;
    static const uint8_t redirect[6]={0xff,0x25,0,0,0,0};
    FlFixedUpdate fn=fl_update;
    memcpy(entry,redirect,sizeof(redirect));
    memcpy(entry+6,&fn,sizeof(fn));
    if (!sj_srv_patch_call_rel32_to_stub(call,signature+11,entry,"FixedUpdate")) return 0;
    fl_orig_update=(FlFixedUpdate)(g_srv_base+r);
    return 1;
}
static double fl_timing_query(int32_t key) {
    switch(key) {
        case 17:return fl_updates;
        case 18:return fl_ticks;
        case 19:return fl_ticks_static;
        case 20:return fl_bursts;
        case 21:return fl_extra;
        case 22:return fl_slow;
        case 23:return fl_update_time*fl_ms_per_count;
        case 24:return fl_max_update*fl_ms_per_count;
        case 25:return fl_max_ticks;
        case 26:return fl_pacer.throttled;
        case 27:return fl_pacer.drained;
        case 28:return fl_pacer.backlog*1000.;
        case 29:return fl_pacer.discarded*1000.;
        case 30:return fl_pacer.cancelled*1000.;
        case 31:return fl_pacer.bypassed;
        case 32:return fl_static_bursts;
        case 33:return fl_received*1000.;
        case 34:return fl_passed*1000.;
        case 35:{
            FILETIME c,e,k,u;
            ULARGE_INTEGER kt,ut;
            if (!GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u)) return -1;
            kt.LowPart=k.dwLowDateTime; kt.HighPart=k.dwHighDateTime;
            ut.LowPart=u.dwLowDateTime; ut.HighPart=u.dwHighDateTime;
            return (kt.QuadPart+ut.QuadPart)/10000.;
        }
        default:return -1;
    }
}

