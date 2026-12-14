/* Only the Lua VM that owns the current v1 SDK call can enable fast paths.
 * Both the runtime's SHA-256 and live layout checks must match first. */
FL_GLOBAL lua_State *fl_owner;
FL_GLOBAL DWORD fl_owner_thread;
FL_GLOBAL uint64_t fl_relocated_thread,fl_other_l;
FL_GLOBAL uint64_t fl_registered_fast,fl_find_calls, fl_luna_calls, fl_luna_hits, fl_direct_calls, fl_zip_hits;
FL_GLOBAL int fl_tag_index,fl_groups_enabled;
FL_GLOBAL int g_srv_direct_verified;
static int fl_direct_count;
static int fl_try_direct(lua_State*,int,uintptr_t,void*);
#if defined(FL_LINKED) && !LJ_HASGCARENA
static void fl_linked_maybe_bind(lua_State *L);
#endif
static int fl_vm_ok(lua_State *L) {
#if defined(FL_LINKED) && !LJ_HASGCARENA
    /* Keep this call on the original path even if it discovers a new VM.
       The following call can then select the correct arena dispatch. */
    if (!fl_owner && L) { fl_linked_maybe_bind(L); return 0; }
#endif
    if(!L || L!=fl_owner) { if(fl_owner) ++fl_other_l; return 0; }
    /* DST hands the same state from its loading thread to the play loop. */
    DWORD thread=GetCurrentThreadId();
    if(thread!=fl_owner_thread){++fl_relocated_thread;fl_owner_thread=thread;}
    return 1;
}
FL_GLOBAL uintptr_t fl_reg_end[SJ_DST_WIN64_LUNA_NCLASSES];
static int fl_reg_valid(int idx,uintptr_t address) {
    uintptr_t begin=g_srv_rvas->luna[idx].reg_table_rva;
    uintptr_t rva=address-g_srv_base;
    return begin && rva>=begin && rva<fl_reg_end[idx] && !((rva-begin)%sizeof(SjLunaReg));
}
static int fl_tables(void) {
    const uintptr_t size=g_srv_rvas->size_of_image;
    for (unsigned i=0;i<SJ_DST_WIN64_LUNA_NCLASSES;i++) {
        uintptr_t start=g_srv_rvas->luna[i].reg_table_rva;
        if (!start) continue;
        uintptr_t r=start;
        for (;;r+=sizeof(SjLunaReg)) {
            if (r>size-sizeof(SjLunaReg) || r-start>sizeof(SjLunaReg)*2048u) return 0;
            const SjLunaReg *entry=(const SjLunaReg*)(g_srv_base+r);
            const char *name=*(const char *const*)entry;
            if (!name) break;
            uintptr_t delta=(uintptr_t)name-g_srv_base;
            if (delta>=size || !memchr(name,0,size-delta)) return 0;
        }
        fl_reg_end[i]=r;
    }
    return 1;
}
static int fl_vm_layout(lua_State *L) {
    if (!L || !lua_checkstack(L,12)) return 0;
    int top=lua_gettop(L);
    if (top!=L->top-L->base || !tvistab(registry(L)) || !tvistab(registry2(L)) ||
        tabV(registry(L))!=lua_topointer(L,LUA_REGISTRYINDEX) ||
        tabV(registry2(L))!=lua_topointer(L,LUA_REGISTRYINDEX2) ||
        tabref(L->env)!=lua_topointer(L,LUA_GLOBALSINDEX)) return 0;
    lua_pushinteger(L,42);
    int ok=tvisnum(L->top-1) && numV(L->top-1)==42;
    lua_pushliteral(L,"FrameLab:765779");
    ok=ok && tvisstr(L->top-1) && strV(L->top-1)->len==15 &&
       strVdata(L->top-1)==lua_tolstring(L,-1,NULL);
    void *ud=lua_newuserdata(L,24);
    ok=ok && tvisudata(L->top-1) && uddata(udataV(L->top-1))==ud && udataV(L->top-1)->len==24;
    lua_createtable(L,4,4);
    ok=ok && tvistab(L->top-1) && tabV(L->top-1)==lua_topointer(L,-1);
    lua_pushboolean(L,1);
    lua_rawseti(L,-2,800001);
    if (ok) {
        GCtab *t=tabV(L->top-1);
        cTValue *v=sj_lj_tab_getu32_fast(t,800001);
        ok=t->asize==5 && t->hmask==3 && v && tvistrue(v);
    }
    lua_settop(L,top);
    return ok;
}
/* The boot option does not identify the VM after ReloadSim. The two DLLs
 * may both remain mapped. Only core.vm knows which owns the current state. */
static int fl_host_vm(void) {
    HMODULE core=GetModuleHandleW(L"plugin_core_vm.dll");
    if (!core) return 0;
    const char *(*get_vm)(int)=(const char*(*)(int))(void*)GetProcAddress(core,"DS_LUAJIT_get_vm_type_name");
    if (!get_vm) return 0;
    const char *name=get_vm(0);
    if (!name) return 0;
    if (!strcmp(name,"jit")) return 1;
    if (!strcmp(name,"jit_gen")) return 2;
    return 0;
}
static int fl_active_vm(void) {
    return fl_state==1 ? fl_host_vm() : 0;
}
static int fl_open_vm(void) {
    if (fl_host_vm()!=1+LJ_HASGCARENA) return -5;
#if LJ_HASGCARENA
    static const char hash[]="57308b663b04ec1699ae631207abb41d320c6e9e1ece007212c6c9bd60eed19a";
    HMODULE m=GetModuleHandleW(L"lua51DS_gengc.dll");
#else
    static const char hash[]="02b0e173c623950fc4d54fc5575d3d70adf8c41e31b438d3279ddc3047cca046";
    HMODULE m=GetModuleHandleW(L"lua51DS.dll");
#endif
    wchar_t path[2048];
    if (!m) return -1;
    DWORD n=GetModuleFileNameW(m,path,2048);
    if (!n || n>=2048 || fl_hash_file(path,hash)!=1) return -2;
    if (!fl_resolve_api(m)) return -3;
    return 1+LJ_HASGCARENA;
}
static int fl_identify_vm(lua_State *L) {
    fl_owner=NULL;
    if (fl_state!=1) return -5;
    int opened=fl_open_vm();
    if (opened<=0) return opened;
    if (!fl_vm_layout(L)) return -4;
#if defined(FL_LINKED)
    if (mainthread(G(L))!=L) return 0;
#endif
    fl_owner_thread=GetCurrentThreadId();
    fl_owner=L;
    return 1+LJ_HASGCARENA;
}

/* Only fill white, newly allocated tables. Others go through lua_rawseti,
 * which executes the VM write barrier. The arena DLL doesn't export its huge
 * object marker routine, so huge objects always use that fallback. */
static int fl_requires_barrier(global_State *g,GCobj *o) {
#if LJ_HASGCMARK
    if (!gc_obj_inarena(g,o)) return 1;
    void *k=gc_obj_key(o);
    return arena_obj_ismarked(ptr2arena(k),ptr2cell(k));
#else
    (void)g;
    return isblack(o)!=0;
#endif
}
