/* Independent DST mod. LuaJIT2 calls plugin_main.lua in the enabled owner's
   environment. The package library passes the active state to this function.
   Only normal game initialization is supported, never an in-game hot switch. */
typedef void *(*FlModService)(const char *,const uint8_t *,size_t);
#include "winmem.inc"
static int fl_mod_query(lua_State *L) {
    double key=lua_tonumber(L,1);
    if (key<0 || !(key<=1251) || key!=(int)key) return 0;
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
DS_PLUGIN_EXPORT int luaopen_framelab_dst_765779(lua_State *L) {
    if (!L || !fl_known_host()) return 0;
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
        if (!fl_host_module(L"Winmm.dll","46f5bce12fc857996cc118888a01e09be51d4b8effa510808a84c93e393e5a4b"))
            return fl_mod_error(L,-52);
        if (fl_known_game(client)!=1) return fl_mod_error(L,-53);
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
        if (fl_activate_engine(client,subscribe,NULL)!=DS_PLUGIN_STARTED) return fl_mod_error(L,-58);
        fl_alloc_notice=fl_scoped_allocator();
    }
    if (fl_state!=1) return fl_mod_error(L,fl_state);
    if (client!=fl_client) return fl_mod_error(L,-59);
    fl_bind(L);
    if (fl_owner!=L || fl_abi!=vm) return fl_mod_error(L,-60);
    lua_pushcclosure(L,fl_mod_query,0);
    return 1;
}
