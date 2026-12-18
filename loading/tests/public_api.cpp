#include "../src/jit_api.hpp"
#include <cstdio>
#include <string_view>
#include <utility>
#include <array>
#include <algorithm>

namespace {
INT_PTR WINAPI unused(){return 0;}
}
int main(){
    using namespace std::literals;
    int module1=0,module2=0;
    auto m1=reinterpret_cast<HMODULE>(&module1);
    auto m2=reinterpret_cast<HMODULE>(&module2);
    bool found=false,other=false,boolean=false,extra=false;
    std::string_view missing;
    auto module=[&](std::string_view name)->HMODULE{
        if(name=="lua51DS.dll"&&found)return m1;
        if(name=="luajit.dll"&&other)return m2;
        return nullptr;
    };
    constexpr std::array required{"luaJIT_setmode"sv,"lua_gettop"sv,"lua_settop"sv,"luaL_loadbuffer"sv,
        "lua_pcall"sv,"lua_pushcclosure"sv,"lua_pushstring"sv,"lua_tolstring"sv,"lua_pushlstring"sv};
    auto address=[&](HMODULE,std::string_view name)->FARPROC{
        if(name==missing)return nullptr;
        if(name=="lua_pushboolean")return boolean?unused:nullptr;
        if(std::find(required.begin(),required.end(),name)==required.end()){extra=true;return nullptr;}
        return unused;
    };
    dstjit::API a;
    if(a.resolve(module,address)||a.owner)return 1;
    found=true;
    if(!a.resolve(module,address)||a.owner!=m1||a.lua.dump||a.pushboolean||extra)return 2;
    other=true;
    if(dstjit::API{}.resolve(module,address))return 3;
    other=false;boolean=true;
    for(auto s:required){
        missing=s;
        if(dstjit::API{}.resolve(module,address))return 4;
    }
    missing={};
    if(!a.resolve(module,address)||!a.pushboolean||extra)return 5;
    std::puts("PASS minimal text loader, optional prewarm, absent/duplicate owners and all required exports");
}
