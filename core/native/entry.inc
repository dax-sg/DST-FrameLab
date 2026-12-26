#if defined(FL_LOCAL_MOD) && !defined(FL_LINKED)
#ifdef FL_V8_LINK
#include "../../core/runtime/cpu.h"
#else
#include "../../core/native/cpu_split.inc"
#endif
#endif
/* Shared engine plan for the SDK and the integrated Windows build. */
static void fl_lua_event(int event,lua_State *L) {
    /* core.vm sends new_state with NULL before creating auxiliary VMs, too.
       A new world owns its caches until the matching close_state only. */
#if !FL_ROLE_CLIENT && defined(FL_SHARD_RELOAD)
    if (event==0 && !fl_context.vm.owner) fl_window_open(&fl_shard_probe);
    if (event==1 && !fl_context.vm.owner) fl_window_reset(&fl_shard_probe,0);
#endif
    if (fl_context.process.state!=1 || event!=1 || !fl_context.vm.owner || L!=fl_context.vm.owner) return;
    /* close_state may be repeated or reentered from cleanup. Only one
       matching close may release a binding. Do not tear down process services. */
    static volatile LONG closing;
    if (InterlockedCompareExchange(&closing,1,0)) return;
#if !FL_ROLE_CLIENT && defined(FL_SHARD_RELOAD)
    extern void fl_server_pair_close(lua_State *L);
    fl_server_pair_close(L);
    fl_window_reset(&fl_shard_probe,fl_context.vm.abi==1 && !fl_context.process.client &&
        !(fl_context.process.compat&FL_COMPAT_EXTERNAL_LOAD) && fl_loading_owns_zip());
#endif
#if defined(FL_LOCAL_MOD) && !defined(FL_LINKED)
#if defined(FL_V8_LINK) && defined(FL_BUNDLED_LOADING) && !defined(FL_UNIT)
    extern void fl_loading_vm_close(lua_State *L);
    fl_loading_vm_close(L);
#endif
    fl_cpu_close();
#endif
#if FL_ROLE_CLIENT
    if(fl_context.process.client)r3_leave_world();
#endif
    /* Only the owning game VM reaches here. Drop the manager and index
       hints before recycled vectors can appear in the next world. */
    sj_srv_anim_cache_reset();
    fl_space_close(&fl_space,L);
    fl_context.vm.owner=NULL;
    fl_context.vm.thread=0;
    fl_context.vm.abi=0;
#if FL_ROLE_CLIENT
    fl_anim_valid=-1;
#endif
    sj_dst_opt_win64_server_on_lua_close(NULL);
    if (fl_context.process.client) sj_dst_opt_win64_on_lua_close(NULL);
    fl_reset_pace(&fl_pacer,NULL);
    InterlockedExchange(&closing,0);
}
static int fl_bind(lua_State *L) {
    if (fl_context.process.state==1 && !fl_context.vm.owner && L) {
#if !FL_ROLE_CLIENT && defined(FL_SHARD_RELOAD)
        fl_window_reset(&fl_shard_probe,0);
#endif
        fl_context.vm.abi=0;
#ifndef FL_UNIT
        if (fl_active_vm()==2) fl_context.vm.abi=fl_arena_entry(0,NULL,L,0);
        else
#endif
            fl_context.vm.abi=fl_identify_vm(L);
        fl_log("runtime_check=%d",fl_context.vm.abi);
    }
    return 0;
}
typedef bool (*FlSubscribe)(void (*)(int,lua_State*));
static int fl_activate_engine(int client,FlSubscribe subscribe,const char **detail) {
    LARGE_INTEGER freq;
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart<=0) {
        if (detail) *detail="FrameLab clock unavailable";
        return DS_PLUGIN_FAILED;
    }
    if (InterlockedCompareExchange(&fl_started,1,0)) return DS_PLUGIN_FAILED;
    fl_context.process.client=client!=0;
    fl_ms_per_count=1000./(double)freq.QuadPart;
    g_srv_log=fl_log;
    fl_context.process.state=fl_known_game(fl_context.process.client);
    if (fl_context.process.state==1 && !fl_known_host()) fl_context.process.state=-44;
    if (fl_context.process.state==1 && *(const uint8_t*)(g_srv_base+g_srv_rvas->bullet.phys_threaded_flag)) fl_context.process.state=-8;
#if defined(FL_LINKED)
    (void)subscribe; /* The integrated build already owns the event callback. */
#else
    if (fl_context.process.state==1 && !subscribe) fl_context.process.state=-42;
#endif
    if (fl_context.process.state==1) fl_context.process.state=fl_plan_resilient(fl_config());
#if !defined(FL_LINKED)
    if (fl_context.process.state==1 && !subscribe(fl_lua_event)) fl_context.process.state=-43;
#endif
#if FL_ROLE_CLIENT
    /* Recheck after registration, immediately before the single publish.
       Never remove a foreign hook or alter live slots on a VM reload. */
    if (fl_context.process.state==1 && fl_context.process.client) {
        unsigned planned=(unsigned)fl_context.process.flags;
        if (fl_yield_render()) {
            fl_disabled_mask|=planned&~(unsigned)fl_context.process.flags;
            fl_module_yield(&fl_modules,FLM_RENDER);
        }
    }
#endif
    if (fl_context.process.state==1) {
        const int64_t begin=fl_now();
        int published=fl_commit();
        fl_module_publish(&fl_modules,published,(uint64_t)(fl_now()-begin));
        if (!published) fl_context.process.state=-18;
    }
    if (fl_context.process.state!=1) {
        fl_module_abort(&fl_modules,fl_context.process.state);
        fl_drop_plan();
    }
    fl_log("profile=" FL_BUILD_TEXT " client=%d state=%d features=%d sites=%d revision=%d",fl_context.process.client,fl_context.process.state,fl_context.process.flags,fl_count,FL_REVISION);
#ifdef FL_BUNDLED_LOADING
#if FL_ROLE_CLIENT
    fl_log("integrated client v=1.15.0 FrameLabScriptCache=%d",!!(fl_context.process.flags&FL_ZIP));
#else
    fl_log("integrated server v=1.12.0 FrameLabScriptCache=%d",!!(fl_context.process.flags&FL_ZIP));
#endif
#endif
    /* The SDK may release failed starts. An inactive package keeps its tiny
       status endpoint available, even when a required signature has changed. */
    return DS_PLUGIN_STARTED;
}
#if defined(FL_LINKED)
#include "single_entry.inc"
#elif defined(FL_LOCAL_MOD)
#include "local_mod.inc"
#else
static int fl_start(const ds_plugin_start_context_v1 *ctx,void *user,const char **detail) {
    (void)user;
    if (!ctx || !ctx->get_service) return DS_PLUGIN_FAILED;
    const uint8_t types[2]={DS_PLUGIN_BOOL,DS_PLUGIN_USERDATA};
    FlSubscribe subscribe=(FlSubscribe)ctx->get_service(ctx->context,"ds_register_lua_event_listener",types,2);
    return fl_activate_engine(ctx->is_client,subscribe,detail);
}
DS_PLUGIN_EXPORT uint32_t ds_plugin_sdk_version(void) {return DS_PLUGIN_SDK_VERSION;}
DS_PLUGIN_EXPORT int ds_plugin_register_v1(const ds_plugin_registration_v1 *sdk) {
    const uint8_t bind_t[1]={DS_PLUGIN_LUA_CFUNCTION};
    const uint8_t query_t[2]={DS_PLUGIN_F64,DS_PLUGIN_I32};
    return sdk && sdk->provide && sdk->set_start &&
        sdk->provide(sdk->context,"FrameLab_Bind",bind_t,1,(void*)fl_bind,NULL) &&
        sdk->provide(sdk->context,"FrameLab_Query",query_t,2,(void*)fl_query,fl_invoke_query) &&
        sdk->set_start(sdk->context,fl_start,NULL);
}
#endif
