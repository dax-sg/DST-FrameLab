/* Offline fixture for the stock Lua functions. This is compiled only by
 * the differential test. It has no game image, network or detour setup. */
#include "framelab.c"
static SjWin64EngineRvas fixture;
static char cls;
static int unused_method(void *p,lua_State *L) { (void)p;(void)L;return 0; }
static SjLunaReg reg[4] = {{"IsVisible",unused_method,NULL},{"HasTag",unused_method,NULL},{"IsValid",unused_method,NULL},{"IsAwake",unused_method,NULL}};
typedef struct FakeEntity {
    void *proxy,*tag,*reserved;
    void *ent,*sim;
    uint32_t guid,generation;
    uint64_t storage[80];
    uint32_t tags[2];
} FakeEntity;
static int fake_leaf(lua_State *L) {
    if(L->top==L->base || !tvisudata(L->base) || udataV(L->base)->len!=sizeof(FakeEntity))return 0;
    FakeEntity *f=lua_touserdata(L,1);
    SjLunaReg *entry=lua_touserdata(L,lua_upvalueindex(1));
    int value;
    if(entry==reg) value=sj_srv_dir_ent_is_visible(f->proxy);
    else if(entry==reg+2)value=sj_srv_dir_ent_is_valid(f->proxy);
    else if(entry==reg+3)value=sj_srv_dir_ent_is_awake(f->proxy);
    else {
        uint32_t hash;
        if(L->top<L->base+2 || !tvisstr(L->base+1) || !fl_checked_tag(strV(L->base+1),&hash))return 0;
        value=sj_srv_dir_ent_has_tag(f->proxy,hash);
    }
    if(value<0)return 0;
    lua_pushboolean(L,value);return 1;
}
static int make_entity(lua_State *L) {
    int visible=lua_toboolean(L,1),valid=lua_toboolean(L,2);
    unsigned nt=L->top-L->base>2?1u:0u;
    FakeEntity *f=lua_newuserdata(L,sizeof(*f));
    memset(f,0,sizeof(*f));
    f->proxy=&f->ent; f->tag=&cls;
    if(valid)f->ent=f->storage;
    uint8_t *p=(uint8_t *)f->storage;
    p[0x128]=(uint8_t)visible;
    p[0x1c4]=nt && L->top-L->base>=5 && lua_toboolean(L,4);
    if(nt && tvisstr(L->base+2)) {
        SjMsvcTagSet *t=(SjMsvcTagSet*)(p+0x150);
        t->data=f->tags;t->count=t->cap=1;
        if(!fl_checked_tag(strV(L->base+2),t->data))return 0;
    }
    lua_getfield(L,LUA_REGISTRYINDEX,"Entity");
    lua_setmetatable(L,-2);
    return 1;
}
__declspec(dllexport) int ai_init(HMODULE vm,lua_State *L) {
    if(!fl_resolve_api(vm) || !fl_vm_layout(L))return 0;
    fl_filter_enabled=fl_roster_enabled=1;
    fl_rosters=fl_roster_candidates=fl_roster_active=fl_roster_fallback=0;
    fl_ai_food=fl_ai_threat=fl_ai_skipped_food=fl_ai_skipped_threat=0;
    fl_ai_guard=fl_ai_end=fl_ai_tail=fl_ai_visible=0;
    fl_context.vm.owner=L; fl_context.vm.thread=GetCurrentThreadId();fl_context.vm.abi=1;fl_context.process.state=1;
    LARGE_INTEGER hz;
    if(!QueryPerformanceFrequency(&hz) || hz.QuadPart<=0)return 0;
    fl_ms_per_count=1000./(double)hz.QuadPart;
    fl_context.process.flags=FL_LUNA|FL_DIRECT;fl_status_enabled=1;fl_context.process.client=0;g_srv_direct_verified=1;
    g_srv_rvas=&fixture;
    g_srv_base=(uintptr_t)reg-32u;
    const unsigned id=SJ_WIN64_LUNA_ENTITY;
    fixture.luna[id].reg_table_rva=(uintptr_t)reg-g_srv_base;
    fl_reg_end[id]=(uintptr_t)(reg+4)-g_srv_base;
    g_srv_luna[id].tag_rva=(uintptr_t)&cls-g_srv_base;
    g_srv_luna[id].thunk_rva=(uintptr_t)&fake_leaf-g_srv_base;
    fl_map[id][0]=4; fl_map[id][1]=5; fl_map[id][2]=2; fl_map[id][3]=3;
    lua_createtable(L,0,2);
    g_srv_luna[id].cached_mt=tabV(L->top-1);
    lua_createtable(L,0,2);
    for(int i=0;i<4;i++) {
        lua_pushlightuserdata(L,reg+i);
        lua_pushcclosure(L,fake_leaf,1);
        lua_setfield(L,-2,reg[i].name);
    }
    lua_pushvalue(L,-1);lua_setfield(L,LUA_GLOBALSINDEX,"Entity");
    lua_setfield(L,-2,"__index");
    lua_setfield(L,LUA_REGISTRYINDEX,"Entity");
    lua_pushcclosure(L,make_entity,0);lua_setfield(L,LUA_GLOBALSINDEX,"make_entity");
    lua_pushcclosure(L,fl_mod_query,0);lua_setfield(L,LUA_GLOBALSINDEX,"q");
    return 1;
}
