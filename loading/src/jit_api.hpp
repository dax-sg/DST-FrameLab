#pragma once
#include <windows.h>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include "dstfast.hpp"

// Resolve the already loaded LuaJIT owner. No second VM is ever loaded
// by FrameLab. The public text loader does not require dump/bytecode APIs.
namespace dstjit {
struct API {
    Lua51 lua{};
    void (*pushlstring)(lua_State*,const char*,size_t){};
    void (*pushboolean)(lua_State*,int){};
    HMODULE owner=nullptr;
    template<class Find,class Symbol>
    bool resolve(Find module,Symbol address){
        HMODULE selected=nullptr;
        for(auto name:{"lua51DS.dll","lua51DS_gengc.dll","lua51.dll","luajit.dll"}){
            auto m=module(name);
            if(!m||!address(m,"luaJIT_setmode"))continue;
            if(selected&&selected!=m)return false;
            selected=m;
        }
        if(!selected)return false;
        auto bind=[&](auto& target,const char* name){
            auto p=address(selected,name);
            static_assert(sizeof p==sizeof target);
            std::memcpy(&target,&p,sizeof p);
            return p!=nullptr;
        };
        if(!bind(lua.gettop,"lua_gettop")||!bind(lua.settop,"lua_settop")||
           !bind(lua.loadbuffer,"luaL_loadbuffer")||!bind(lua.pcall,"lua_pcall")||
           !bind(lua.pushcclosure,"lua_pushcclosure")||!bind(lua.pushstring,"lua_pushstring")||
           !bind(lua.tolstring,"lua_tolstring")||!bind(pushlstring,"lua_pushlstring"))return false;
        bind(pushboolean,"lua_pushboolean"); // optional modmain result only
        owner=selected;
        return true;
    }
};
inline API api;
inline bool ready(){
    // A failed modmain probe must not poison a later plugin_main attempt.
    // Refuse a second owner if another Lua runtime appears in the process.
    API candidate;
    if(!candidate.resolve(GetModuleHandleA,GetProcAddress))return false;
    static std::mutex mu;
    std::lock_guard lock(mu);
    if(api.owner)return api.owner==candidate.owner;
    api=candidate;return true;
}
}
