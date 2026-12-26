/* Standalone LuaJIT2 fixture. Include each peer's exact adapter. No host
 * memory reads, metrics or functions from another program. */
#include <order_p8.c>
static volatile uint32_t live_check;
static int isolated_cost(lua_State *L){
    unsigned mode=(unsigned)lua_tonumber(L,1);
    const unsigned loops=256;
    FlRepeat *r=&fl_space.repeat;
    FlRepeatKey k=r->key;
    uint32_t ids[FL_REPLAY_MAX];
    LARGE_INTEGER f,b,e;
    if(r->count!=576 || r->ready!=2){lua_pushnumber(L,-1);return 1;}
    unsigned saved=r->remaining;
    r->remaining=loops;
    memcpy(ids,r->order,576*sizeof(*ids));
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&b);
    for(unsigned j=0;j<loops;j++){
        if(!mode){
            size_t nc=fl_repeat_match(r,&k,cells16,cells16+1,ids);
            if(nc!=576)abort();
            live_check^=ids[j%nc];
        }else{
            if(mode==1)lua_createtable(L,576,0);
            else fl_push_ordered(L,ids,576);
            if(!tvistab(L->top-1))abort();
            live_check^=tabV(L->top-1)->asize;
            --L->top;
        }
    }
    QueryPerformanceCounter(&e);r->remaining=saved;
    lua_pushnumber(L,(double)(e.QuadPart-b.QuadPart)*1.e9/(double)f.QuadPart/loops);
    return 1;
}
LAB int init_bench(HMODULE h,lua_State *L){
    if(!order_setup(h,L))return 0;
    lua_pushcclosure(L,isolated_cost,0);
    lua_setfield(L,LUA_GLOBALSINDEX,"parts");
    return 1;
}
