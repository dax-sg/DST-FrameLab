/* Private mod API: 940 poll, 941 leave, 942 protocol. Never accepts masks,
   process IDs or handles from Lua. Only this mod's owning VM is supported. */
static int fl_cpu_query(lua_State *L, int op) {
    int rc=FL_CPU_INPUT;
    if (L==fl_context.vm.owner && fl_context.process.state==1 && fl_context.vm.abi>0) {
        if (op==942) rc=1;
        else if (op==941) rc=fl_cpu_leave(FL_CPU_IDLE);
        else {
            int top=lua_gettop(L);
            uint64_t selected=0;
            if (top>=3 && top<=130 && (!fl_context.process.client || top==3) && lua_type(L,2)==LUA_TSTRING) {
                size_t nw=0;
                const char *world=lua_tolstring(L,2,&nw);
                for (int i=3; i<=top; ++i) {
                    if (lua_type(L,i)!=LUA_TSTRING) continue;
                    size_t size=0;
                    const char *user=lua_tolstring(L,i,&size);
                    uint64_t tag=fl_cpu_tag(world,nw,user,size);
                    if (!tag || (!fl_context.process.client && !fl_cpu_peer(false,tag))) continue;
                    if (selected && tag!=selected) { selected=0; break; }
                    selected=tag;
                }
            }
            rc=selected ? fl_cpu_tick(fl_context.process.client!=0,selected) : fl_cpu_leave(FL_CPU_WAIT);
        }
    }
    lua_pushinteger(L,rc);
    return 1;
}
