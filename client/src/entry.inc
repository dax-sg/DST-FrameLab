#if defined(FL_LOCAL_MOD) && !defined(FL_LINKED)
#include "cpu_split.inc"
#endif
/* Shared engine plan for the SDK and the integrated Windows build. */
static void fl_lua_event(int event,lua_State *L) {
    /* core.vm sends new_state with NULL before creating auxiliary VMs, too.
       A new world owns its caches until the matching close_state only. */
    if (fl_state!=1 || event!=1 || !fl_owner || L!=fl_owner) return;
#if defined(FL_LOCAL_MOD) && !defined(FL_LINKED)
    fl_cpu_close();
#endif
    if(fl_client)r3_leave_world();
    fl_owner=NULL;
    fl_abi=0;
    fl_anim_valid=-1;
    sj_dst_opt_win64_server_on_lua_close(NULL);
    if (fl_client) sj_dst_opt_win64_on_lua_close(NULL);
    fl_reset_pace(&fl_pacer,NULL);
}
static int fl_bind(lua_State *L) {
    if (fl_state==1 && !fl_owner && L) {
        fl_abi=0;
#ifndef FL_UNIT
        if (fl_active_vm()==2) fl_abi=fl_arena_entry(0,NULL,L,0);
        else
#endif
            fl_abi=fl_identify_vm(L);
        fl_log("runtime_check=%d",fl_abi);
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
    fl_client=client!=0;
    fl_ms_per_count=1000./(double)freq.QuadPart;
    g_srv_log=fl_log;
    fl_state=fl_known_game(fl_client);
    if (fl_state==1 && !fl_known_host()) fl_state=-44;
    if (fl_state==1 && *(const uint8_t*)(g_srv_base+g_srv_rvas->bullet.phys_threaded_flag)) fl_state=-8;
#if defined(FL_LINKED)
    (void)subscribe; /* The integrated build already owns the event callback. */
#else
    if (fl_state==1 && !subscribe) fl_state=-42;
#endif
    if (fl_state==1) fl_state=fl_plan_resilient(fl_config());
#if !defined(FL_LINKED)
    if (fl_state==1 && !subscribe(fl_lua_event)) fl_state=-43;
#endif
    /* Recheck after registration, immediately before the single publish.
       Never remove a foreign hook or alter live slots on a VM reload. */
    if (fl_state==1 && fl_client) {
        unsigned planned=(unsigned)fl_flags;
        if (fl_yield_render()) fl_disabled_mask|=planned&~(unsigned)fl_flags;
    }
    if (fl_state==1 && !fl_commit()) fl_state=-18;
    if (fl_state<0) fl_drop_plan();
    fl_log("profile=" FL_BUILD_TEXT " client=%d state=%d features=%d sites=%d",fl_client,fl_state,fl_flags,fl_count);
#ifdef FL_BUNDLED_LOADING
    fl_log("integrated client v=1.12.0 FrameLabScriptCache=%d",!!(fl_flags&FL_ZIP));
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
