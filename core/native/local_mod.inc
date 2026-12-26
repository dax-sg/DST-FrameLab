/* Independent DST mod. LuaJIT2 calls plugin_main.lua in the enabled owner's
   environment. The package library passes the active state to this function.
   Only normal game initialization is supported, never an in-game hot switch. */
typedef void *(*FlModService)(const char *,const uint8_t *,size_t);
#if FL_ROLE_CLIENT
#include "../../client/src/winmem.inc"
#endif
#include "cpu_bridge.inc"
#include "../runtime/resource_report.h"
/* Bounded read-only batches only. The mutable render controls, allocator
   and AI dispatch are never part of these ranges. The VM owns the result. */
static void fl_read_range(lua_State *L,int start,int stop,int offset) {
    for(int k=start;k<=stop;++k){
        lua_pushnumber(L,fl_query(k));
        lua_rawseti(L,-2,k-offset);
    }
}
static int fl_batch_query(lua_State *L,int batch){
    if(!lua_checkstack(L,3))return 0;
#ifdef FL_V8_LINK
    if(batch==FL_RESOURCE_BATCH){
        if(!fl_context.vm.owner || fl_context.process.state!=1)return 0;
        FlResourceReport result={0};
        if(!fl_resource_report(&result))return 0;
        result.field[38]=fl_context.vm.generation;
        result.field[40]=fl_context.vm.abi;
        lua_createtable(L,FL_RESOURCE_COUNT,1);
        for(int i=0;i<=FL_RESOURCE_COUNT;++i){
            lua_pushnumber(L,(double)result.field[i]);
            lua_rawseti(L,-2,i);
        }
        return 1;
    }
#endif
    if(batch==1382){
        lua_createtable(L,0,90);
        fl_read_range(L,FLM_BASE,FLM_BASE+1+FLM_STRIDE*FLM_COUNT,0);
        fl_read_range(L,1380,FL_REVISION_KEY,0);
        fl_read_range(L,FLM_LOAD_BASE,FLM_LOAD_BASE+17,0);
        return 1;
    }
    if(batch==1383){
        const int last=FL_ROLE_CLIENT ? 79 : 105;
        lua_createtable(L,last+1,0);
        fl_read_range(L,0,last,0);
        return 1;
    }
#if FL_ROLE_CLIENT
    if(batch==1384){
        lua_createtable(L,57,0);
        fl_read_range(L,954,999,953);
        fl_read_range(L,910,920,863);
        return 1;
    }
#endif
    return 0;
}
static int fl_mod_query(lua_State *L) {
    double key=lua_tonumber(L,1);
    if (key<0 || !(key<=FLM_QUERY_MAX) || key!=(int)key) return 0;
    if ((key>=1382 && key<=1384) || key==FL_RESOURCE_BATCH) return fl_batch_query(L,(int)key);
    if (key>=940 && key<=942) return fl_cpu_query(L,(int)key);
#if FL_ROLE_CLIENT
    if(key==91) lua_pushnumber(L,fl_alloc_notice);
    else if(key==92 || key==93) lua_pushnumber(L,fl_app_mem((int)key));
    else
#else
    if(key==903) {
        if(fl_roster_enabled && !fl_context.process.client && fl_context.process.state==1 && fl_context.vm.abi==1)fl_prefetch_brains(L);
        return 0;
    }
    if(key==902) {
        int n=fl_roster_enabled && !fl_context.process.client && fl_context.process.state==1 && fl_context.vm.abi==1 ? fl_ai_roster(L) : -1;
        if(n<0)++fl_roster_fallback;
        lua_pushnumber(L,n);
        return 1;
    }
    if(key==901) {
        int n=fl_filter_enabled && !fl_context.process.client && fl_context.process.state==1 && fl_context.vm.abi==1 ? fl_ai_prefix(L) : 0;
        lua_pushnumber(L,n);
        return 1;
    }
    if(key==900) {
        int ok=fl_status_enabled && !fl_context.process.client && fl_context.process.state==1 && fl_context.vm.abi==1 &&
               (fl_context.process.flags&FL_LUNA) && fl_tree_save(L);
        lua_pushnumber(L,ok);
        return 1;
    }
#endif
    lua_pushnumber(L,fl_query((int)key));
    return 1;
}
static int fl_mod_error(lua_State *L,int code) {
    fl_log("Local mod inactive (%d)",code);
    lua_pushinteger(L,code);
    return 1;
}
/* Only inspect already-loaded modules in the current process. System DLLs
   and the LuaJIT2 Winmm/Injector pair are never counted as proxy conflicts. */
static int fl_local_proxy(const wchar_t *name) {
    HMODULE module=GetModuleHandleW(name);
    wchar_t exe[2048],dll[2048],*slash;
    if (!module) return 0;
    DWORD n=GetModuleFileNameW(NULL,exe,2048);
    DWORD m=GetModuleFileNameW(module,dll,2048);
    if (!n || n>=2048 || !m || m>=2048 || !(slash=wcsrchr(exe,L'\\'))) return 0;
    size_t prefix=(size_t)(slash-exe)+1;
    return m>prefix && !_wcsnicmp(exe,dll,prefix) && !_wcsicmp(dll+prefix,name);
}
static int fl_detect_compat(lua_State *L,int client) {
    int bits=0;
#if FL_ROLE_CLIENT
    /* The mod roster can precede native registration. Subscription alone
       never sets this flag. A loaded module wins over a changed preference. */
    if (client && lua_type(L,6)==LUA_TBOOLEAN && lua_toboolean(L,6))
        bits|=FL_COMPAT_WILD;
    if (client && fl_wild_resident()) bits|=FL_COMPAT_WILD|FL_COMPAT_WILD_DLL;
#endif
    if (client && ((lua_type(L,2)==LUA_TBOOLEAN && lua_toboolean(L,2)) ||
                   GetModuleHandleW(L"dst_animation_tween.dll"))) bits|=FL_COMPAT_TWEEN;
    if ((lua_type(L,3)==LUA_TBOOLEAN && lua_toboolean(L,3)) ||
        GetModuleHandleW(L"loadprof.dll") || GetModuleHandleW(L"fastjump.dll"))
        bits|=FL_COMPAT_EXTERNAL_LOAD;
    if (fl_local_proxy(L"dinput8.dll") || fl_local_proxy(L"iphlpapi.dll") ||
        fl_local_proxy(L"version.dll") || fl_local_proxy(L"dbghelp.dll")) bits|=FL_COMPAT_PROXY;
    return bits;
}
int FL_ENTRY(lua_State *L) {
    if (!L || !fl_known_host()) return 0;
#if FL_ROLE_CLIENT && defined(FL_BUNDLED_LOADING)
    /* Keep the public loader usable even when a new client fails the
       native profile. The simulation and renderer require the full layout. */
    extern int fl_verified_layout(void);
    if (!fl_verified_layout()) return 0;
#endif
    int vm=fl_host_vm();
    if (vm==1) {
        if (fl_open_vm()!=1 || !fl_vm_layout(L) || mainthread(G(L))!=L) return 0;
    } else if (vm==2) {
        if (!fl_arena_entry(-2,NULL,L,0)) return 0;
    } else return 0;
    const int client=FL_ROLE_CLIENT;
    if (lua_type(L,1)!=LUA_TBOOLEAN || !!lua_toboolean(L,1)!=client) return fl_mod_error(L,-59);
    if (fl_context.vm.owner && fl_context.vm.owner!=L) return fl_mod_error(L,-51);
    if (!fl_started) {
        HMODULE inj=GetModuleHandleW(L"Injector.dll");
        FlModService lookup=inj?(FlModService)(void *)GetProcAddress(inj,"ds_host_lookup_service_typed"):NULL;
        if (!lookup) return fl_mod_error(L,-54);
        const uint8_t query[]={DS_PLUGIN_F64,DS_PLUGIN_I32};
        if (lookup("FrameLab_Query",query,2) || GetModuleHandleW(L"plugin_framelab.dll")) return fl_mod_error(L,-55);
        const uint8_t subtypes[]={DS_PLUGIN_BOOL,DS_PLUGIN_USERDATA};
        FlSubscribe subscribe=(FlSubscribe)lookup("ds_register_lua_event_listener",subtypes,2);
        if (!subscribe) return fl_mod_error(L,-56);
        /* LuaJIT may close and reopen its state on ReloadSim. The plugin bus
           and native engine own callbacks until this game process exits. */
        HMODULE self=NULL;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                                (LPCWSTR)(const void *)&__ImageBase,&self) ||
            self!=(HMODULE)&__ImageBase) return fl_mod_error(L,-57);
        fl_context.process.compat=fl_detect_compat(L,client);
#if FL_ROLE_CLIENT
        r3_selected=lua_type(L,4)==LUA_TBOOLEAN && lua_toboolean(L,4);
        r3_mask_opt=r3_selected && lua_type(L,5)==LUA_TBOOLEAN && lua_toboolean(L,5);
#endif
        if (fl_activate_engine(client,subscribe,NULL)!=DS_PLUGIN_STARTED) return fl_mod_error(L,-58);
#if FL_ROLE_CLIENT
        if (fl_context.process.state==1) fl_alloc_notice=fl_scoped_allocator();
#endif
    }
    if (fl_context.process.state!=1) return fl_mod_error(L,fl_context.process.state);
    if (client!=fl_context.process.client) return fl_mod_error(L,-59);
    fl_bind(L);
    if (fl_context.vm.owner!=L || fl_context.vm.abi!=vm) return fl_mod_error(L,-60);
#if FL_ROLE_CLIENT
    if (lua_type(L,6)==LUA_TBOOLEAN && lua_toboolean(L,6)) fl_wild_seen_enabled=1;
#endif
    lua_pushcclosure(L,fl_mod_query,0);
    return 1;
}
