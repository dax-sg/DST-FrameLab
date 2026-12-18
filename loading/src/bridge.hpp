#pragma once
#include "dstfast.hpp"
#include <cstring>

inline bool api_ok(const Lua51* a) {
    return a && a->gettop && a->settop && a->loadbuffer && a->pcall &&
           a->pushcclosure && a->pushstring && a->tolstring;
}
inline bool has_text(const char* s) { return s && *s; }

// Lua functions are supplied by the owner of this VM. Never bind a second
// Lua runtime to a foreign lua_State. All calls here run on the VM thread.
struct Frame {
    lua_State* L;
    const Lua51* a;
    int top;
    Log logger;
    Frame(lua_State* l,const Lua51* api,Log log):L(l),a(api),top(api->gettop(l)),logger(log){}
    Frame(const Frame&)=delete;
    ~Frame(){a->settop(L,top);}
    int error(const char* name){
        const char* msg=a->tolstring(L,-1,nullptr);
        if(logger) logger("%s: %s",name,msg?msg:"Lua error");
        return SCRIPT_ERROR;
    }
    template<size_t N, class Push>
    int run(const char (&code)[N],const char* name,Push args,int* boolResult=nullptr) {
        a->settop(L,top);
        if(a->loadbuffer(L,code,N-1,name)) return error(name);
        int n=args();
        if(a->pcall(L,n,boolResult?1:0,0)) return error(name);
        if(boolResult) {
            auto p=a->tolstring(L,-1,nullptr);
            *boolResult=p && !std::strcmp(p,"1");
        }
        a->settop(L,top);
        return OK;
    }
};
