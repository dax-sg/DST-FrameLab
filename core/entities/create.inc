/* Adaptation of sj_srv_dir_sim_create_entity_r28 (StarveJIT, MIT).
 * Use the active fesily API for rooted allocation and barriers. Reserve a
 * vacant GUID slot before creating the engine object. Never attempt a second
 * creation on a failure after the first successful engine call. */
FL_GLOBAL uint64_t fl_created,fl_create_mismatch;
static int fl_create_entity(lua_State *L,void *sim_proxy) {
    typedef void *(*Alloc)(size_t);
    typedef void (*Free)(void*);
    typedef void *(*Create)(void*,uint8_t);
    typedef void *(*Construct)(void*,void*);
#if FL_ROLE_CLIENT
    /* Defer before allocating Lua userdata, reserving a GUID or making
       any call through the game's allocator. The stock method runs once. */
    if (fl_context.process.compat&FL_COMPAT_WILD) return 0;
#endif /* FL_ROLE_CLIENT */
    if (!sim_proxy || fl_create_mismatch || G(L)!=g_srv_lua_cache_g ||
        g_srv_ent_mt_ref<=0 || !lua_checkstack(L,9)) return 0;
    const int saved=lua_gettop(L);
    uint8_t *sim=*(uint8_t**)sim_proxy;
    uint8_t *em=sim?*(uint8_t**)(sim+0x78):NULL;
    if (!em || saved!=1) return 0;
    GCtab *ents=sj_current_plain_ents(L,g_srv_ents_key_ref);
    GCstr *key=sj_binding_key(L,g_srv_entity_hi_ref,"Entity");
    if (!ents || !key || !sj_binding_matches_mt(L,g_srv_ent_mt_ref,key)) return 0;
    /* The table and userdata are rooted throughout any GC or stack growth. */
    settabV(L,L->top,ents); L->top++;
    const int ent_table=saved+1;
    uint8_t *payload=(uint8_t*)lua_newuserdata(L,24);
    memset(payload,0,24);
    const int userdata=saved+2;
    lua_createtable(L,0,1);
    const int wrapper=saved+3;
    lua_pushvalue(L,userdata);
    lua_setfield(L,wrapper,"Entity");
    lua_rawgeti(L,LUA_REGISTRYINDEX,g_srv_ent_mt_ref);
    if (!tvistab(L->top-1) || !sj_binding_matches_mt(L,g_srv_ent_mt_ref,key)) goto fallback;
    lua_setmetatable(L,userdata);
    if (ents!=sj_current_plain_ents(L,g_srv_ents_key_ref) ||
        *(uint8_t**)sim_proxy!=sim || *(uint8_t**)(sim+0x78)!=em) goto fallback;
    uint32_t expected=*(const uint32_t*)(em+8);
    if (!expected || expected>INT32_MAX) goto fallback;
    cTValue *prior=sj_lj_tab_getu32_fast(ents,expected);
    if (prior && !tvisnil(prior)) goto fallback;
    /* rawseti allocates any needed hash slots while creation can still abort. */
    lua_pushvalue(L,wrapper);
    lua_rawseti(L,ent_table,(int)expected);
    void *object=((Alloc)(g_srv_base+g_srv_rvas->direct.fn_klei_alloc))(24);
    if (!object) goto release_slot;
    uint8_t *ent=((Create)(g_srv_base+g_srv_rvas->direct.fn_em_create_ent))(em,0);
    if (!ent) {
        ((Free)(g_srv_base+g_srv_rvas->spatial.klei_free))(object);
        goto release_slot;
    }
    ((Construct)(g_srv_base+g_srv_rvas->direct.fn_ent_proxy_ctor))(object,ent);
    uint32_t guid=*(const uint32_t*)(ent+8);
    *(void**)payload=object;
    *(void**)(payload+8)=(void*)(g_srv_base+g_srv_rvas->luna[SJ_WIN64_LUNA_ENTITY].tag_rva);
    payload[0x10]=1;
    *(uint32_t*)(payload+0x14)=++*(uint32_t*)(g_srv_base+g_srv_rvas->direct.ent_proxy_ctr);
    if (guid!=expected) {
        fl_create_mismatch++;
        lua_pushnil(L); lua_rawseti(L,ent_table,(int)expected);
        lua_pushvalue(L,wrapper); lua_rawseti(L,ent_table,(int)guid);
    }
    lua_settop(L,userdata); /* Return only the top value from our C call. */
    fl_created++;
    return 1;
release_slot:
    lua_pushnil(L); lua_rawseti(L,ent_table,(int)expected);
fallback:
    lua_settop(L,saved);
    return 0;
}