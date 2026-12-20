/* Independent DST mod. LuaJIT2 calls plugin_main.lua in the enabled owner's
   environment. The package library passes the active state to this function.
   Only normal game initialization is supported, never an in-game hot switch. */
typedef void *(*FlModService)(const char *,const uint8_t *,size_t);
#include "winmem.inc"
#include "cpu_bridge.inc"
static int fl_mod_query(lua_State *L) {
    double key=lua_tonumber(L,1);
    if (key<0 || !(key<=1251) || key!=(int)key) return 0;
    if (key>=940 && key<=942) return fl_cpu_query(L,(int)key);
    if(key==91) lua_pushnumber(L,fl_alloc_notice);
    else if(key==92 || key==93) lua_pushnumber(L,fl_app_mem((int)key));
    else lua_pushnumber(L,fl_query((int)key));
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
    /* The mod roster can precede native registration. Subscription alone
       never sets this flag. A loaded module wins over a changed preference. */
    if (client && lua_type(L,6)==LUA_TBOOLEAN && lua_toboolean(L,6))
        bits|=FL_COMPAT_WILD;
    if (client && fl_wild_resident()) bits|=FL_COMPAT_WILD|FL_COMPAT_WILD_DLL;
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
#ifdef FL_BUNDLED_LOADING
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
    /* Client-only package. The server build owns world pacing and simulation. */
    if (lua_type(L,1)!=LUA_TBOOLEAN || !lua_toboolean(L,1)) return fl_mod_error(L,-59);
    const int client=1;
    if (fl_owner && fl_owner!=L) return fl_mod_error(L,-51);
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
        fl_compat=fl_detect_compat(L,client);
        r3_selected=lua_type(L,4)==LUA_TBOOLEAN && lua_toboolean(L,4);
        r3_mask_opt=r3_selected && lua_type(L,5)==LUA_TBOOLEAN && lua_toboolean(L,5);
        if (fl_activate_engine(client,subscribe,NULL)!=DS_PLUGIN_STARTED) return fl_mod_error(L,-58);
        if (fl_state==1) fl_alloc_notice=fl_scoped_allocator();
    }
    if (fl_state!=1) return fl_mod_error(L,fl_state);
    if (client!=fl_client) return fl_mod_error(L,-59);
    fl_bind(L);
    if (fl_owner!=L || fl_abi!=vm) return fl_mod_error(L,-60);
    if (lua_type(L,6)==LUA_TBOOLEAN && lua_toboolean(L,6)) fl_wild_seen_enabled=1;
    lua_pushcclosure(L,fl_mod_query,0);
    return 1;
}
