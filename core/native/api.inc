FL_GLOBAL __typeof__(&luaL_checkinteger) fl_api_luaL_checkinteger;
#define luaL_checkinteger fl_api_luaL_checkinteger
FL_GLOBAL __typeof__(&luaL_checklstring) fl_api_luaL_checklstring;
#define luaL_checklstring fl_api_luaL_checklstring
FL_GLOBAL __typeof__(&luaL_checknumber) fl_api_luaL_checknumber;
#define luaL_checknumber fl_api_luaL_checknumber
FL_GLOBAL __typeof__(&luaL_loadbuffer) fl_api_luaL_loadbuffer;
#define luaL_loadbuffer fl_api_luaL_loadbuffer
FL_GLOBAL __typeof__(&luaL_optlstring) fl_api_luaL_optlstring;
#define luaL_optlstring fl_api_luaL_optlstring
FL_GLOBAL __typeof__(&luaL_ref) fl_api_luaL_ref;
#define luaL_ref fl_api_luaL_ref
FL_GLOBAL __typeof__(&lua_checkstack) fl_api_lua_checkstack;
#define lua_checkstack fl_api_lua_checkstack
FL_GLOBAL __typeof__(&lua_createtable) fl_api_lua_createtable;
#define lua_createtable fl_api_lua_createtable
FL_GLOBAL __typeof__(&lua_error) fl_api_lua_error;
#define lua_error fl_api_lua_error
FL_GLOBAL __typeof__(&lua_getfield) fl_api_lua_getfield;
#define lua_getfield fl_api_lua_getfield
FL_GLOBAL __typeof__(&lua_gettop) fl_api_lua_gettop;
#define lua_gettop fl_api_lua_gettop
FL_GLOBAL __typeof__(&lua_insert) fl_api_lua_insert;
#define lua_insert fl_api_lua_insert
FL_GLOBAL __typeof__(&lua_pcall) fl_api_lua_pcall;
#define lua_pcall fl_api_lua_pcall
FL_GLOBAL __typeof__(&lua_pushboolean) fl_api_lua_pushboolean;
#define lua_pushboolean fl_api_lua_pushboolean
FL_GLOBAL __typeof__(&lua_pushcclosure) fl_api_lua_pushcclosure;
#define lua_pushcclosure fl_api_lua_pushcclosure
FL_GLOBAL __typeof__(&lua_pushinteger) fl_api_lua_pushinteger;
#define lua_pushinteger fl_api_lua_pushinteger
FL_GLOBAL __typeof__(&lua_pushlstring) fl_api_lua_pushlstring;
#define lua_pushlstring fl_api_lua_pushlstring
FL_GLOBAL __typeof__(&lua_pushstring) fl_api_lua_pushstring;
#define lua_pushstring fl_api_lua_pushstring
FL_GLOBAL __typeof__(&lua_pushvalue) fl_api_lua_pushvalue;
#define lua_pushvalue fl_api_lua_pushvalue
FL_GLOBAL __typeof__(&lua_rawget) fl_api_lua_rawget;
#define lua_rawget fl_api_lua_rawget
FL_GLOBAL __typeof__(&lua_rawgeti) fl_api_lua_rawgeti;
#define lua_rawgeti fl_api_lua_rawgeti
FL_GLOBAL __typeof__(&lua_rawseti) fl_api_lua_rawseti;
#define lua_rawseti fl_api_lua_rawseti
FL_GLOBAL __typeof__(&lua_remove) fl_api_lua_remove;
#define lua_remove fl_api_lua_remove
FL_GLOBAL __typeof__(&lua_setfuncchunkname) fl_api_lua_setfuncchunkname;
#define lua_setfuncchunkname fl_api_lua_setfuncchunkname
FL_GLOBAL __typeof__(&lua_settop) fl_api_lua_settop;
#define lua_settop fl_api_lua_settop
FL_GLOBAL __typeof__(&lua_topointer) fl_api_lua_topointer;
#define lua_topointer fl_api_lua_topointer
FL_GLOBAL __typeof__(&lua_tolstring) fl_api_lua_tolstring;
#define lua_tolstring fl_api_lua_tolstring
FL_GLOBAL __typeof__(&lua_newuserdata) fl_api_lua_newuserdata;
#define lua_newuserdata fl_api_lua_newuserdata
FL_GLOBAL __typeof__(&lua_type) fl_api_lua_type;
#define lua_type fl_api_lua_type
FL_GLOBAL __typeof__(&lua_pushnumber) fl_api_lua_pushnumber;
#define lua_pushnumber fl_api_lua_pushnumber
FL_GLOBAL __typeof__(&lua_pushnil) fl_api_lua_pushnil;
#define lua_pushnil fl_api_lua_pushnil
FL_GLOBAL __typeof__(&lua_toboolean) fl_api_lua_toboolean;
#define lua_toboolean fl_api_lua_toboolean
FL_GLOBAL __typeof__(&lua_setmetatable) fl_api_lua_setmetatable;
#define lua_setmetatable fl_api_lua_setmetatable
FL_GLOBAL __typeof__(&lua_getmetatable) fl_api_lua_getmetatable;
#define lua_getmetatable fl_api_lua_getmetatable
FL_GLOBAL __typeof__(&lua_touserdata) fl_api_lua_touserdata;
#define lua_touserdata fl_api_lua_touserdata
FL_GLOBAL __typeof__(&lua_setfield) fl_api_lua_setfield;
#define lua_setfield fl_api_lua_setfield
FL_GLOBAL __typeof__(&lua_tonumber) fl_api_lua_tonumber;
#define lua_tonumber fl_api_lua_tonumber
FL_GLOBAL __typeof__(&lua_pushlightuserdata) fl_api_lua_pushlightuserdata;
#define lua_pushlightuserdata fl_api_lua_pushlightuserdata
FL_GLOBAL __typeof__(&lua_tocfunction) fl_api_lua_tocfunction;
#define lua_tocfunction fl_api_lua_tocfunction
FL_GLOBAL __typeof__(&lua_rawset) fl_api_lua_rawset;
#define lua_rawset fl_api_lua_rawset
FL_GLOBAL __typeof__(&lua_next) fl_api_lua_next;
#define lua_next fl_api_lua_next
FL_GLOBAL __typeof__(&lua_getinfo) fl_api_lua_getinfo;
#define lua_getinfo fl_api_lua_getinfo
static int fl_resolve_api(HMODULE library) {
    FL_RESOLVE(lua_next);
    FL_RESOLVE(lua_getinfo);

    FL_RESOLVE(luaL_checkinteger);
    FL_RESOLVE(luaL_checklstring);
    FL_RESOLVE(luaL_checknumber);
    FL_RESOLVE(luaL_loadbuffer);
    FL_RESOLVE(luaL_optlstring);
    FL_RESOLVE(luaL_ref);
    FL_RESOLVE(lua_checkstack);
    FL_RESOLVE(lua_createtable);
    FL_RESOLVE(lua_error);
    FL_RESOLVE(lua_getfield);
    FL_RESOLVE(lua_gettop);
    FL_RESOLVE(lua_insert);
    FL_RESOLVE(lua_pcall);
    FL_RESOLVE(lua_pushboolean);
    FL_RESOLVE(lua_pushcclosure);
    FL_RESOLVE(lua_pushinteger);
    FL_RESOLVE(lua_pushlstring);
    FL_RESOLVE(lua_pushstring);
    FL_RESOLVE(lua_pushvalue);
    FL_RESOLVE(lua_rawget);
    FL_RESOLVE(lua_rawgeti);
    FL_RESOLVE(lua_rawseti);
    FL_RESOLVE(lua_remove);
    FL_RESOLVE(lua_setfuncchunkname);
    FL_RESOLVE(lua_settop);
    FL_RESOLVE(lua_topointer);
    FL_RESOLVE(lua_tolstring);
    FL_RESOLVE(lua_newuserdata);
    FL_RESOLVE(lua_type);
    FL_RESOLVE(lua_pushnumber);
    FL_RESOLVE(lua_pushnil);
    FL_RESOLVE(lua_toboolean);
    FL_RESOLVE(lua_setmetatable);
    FL_RESOLVE(lua_getmetatable);
    FL_RESOLVE(lua_touserdata);
    FL_RESOLVE(lua_setfield);
    FL_RESOLVE(lua_tonumber);
    FL_RESOLVE(lua_pushlightuserdata);
    FL_RESOLVE(lua_tocfunction);
    FL_RESOLVE(lua_rawset);
    return 1;
}

