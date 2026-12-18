// Register only the DST 768513 client simulation callbacks used by the mod.
// No executable-page edits. Input verifies the client and both plugins first.
#include <windows.h>
#include "client768513.hpp"
#include "method_table.hpp"
namespace dst768513 {
namespace {
using InitLua = void (*)(Simulation*);
using Reset = bool (*)(Simulation*);
struct ClientMethods {
    InitLua register_game_libraries;
    void* other[3];
    Reset reset_game;
};
static_assert(offsetof(ClientMethods,reset_game)==32);
InitLua game_libraries;
Reset game_reset;
Begin load_world,begin_vm;
Log trace;
Game api{};
void libraries(Simulation* sim) {
    game_libraries(sim);
    if(!sim->lua)return;
    const auto rc=begin_vm(sim,&api);
    trace("Game Lua libraries ready: cache setup=%d",rc);
}
bool reset(Simulation* sim){
    if (!game_reset(sim))return false;
    if(sim->lua&&load_world){
        const auto rc=load_world(sim,&api);
        trace("Game main completed: fastjump setup=%d",rc);
    }
    return true;
}
}
bool enable(Log logger,Begin load,Begin jump){
    if(!logger||!load||trace)return false;
    auto* client=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    if(!client)return false;
    // 768513 .rdata may have pages with temporary protections from other
    // components. Read the verified section only when all pages are readable.
    constexpr size_t rdata=0x4bf000,length=0xf0fcf;
    for(auto cursor=client+rdata;cursor<client+rdata+length;){
        MEMORY_BASIC_INFORMATION part{};
        if(!VirtualQuery(cursor,&part,sizeof(part))||part.AllocationBase!=client||
           part.State!=MEM_COMMIT||part.Type!=MEM_IMAGE||
           (part.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
        cursor=static_cast<unsigned char*>(part.BaseAddress)+part.RegionSize;
    }
    auto pos=simulation_table(client+rdata,length,uintptr_t(client+0x2bb50),uintptr_t(client+0x2fa10));
    if(pos==SIZE_MAX){logger("simulation table absent or ambiguous, leaving game unchanged");return false;}
    logger("simulation layout verified, jump=%d",int(jump!=nullptr));
    auto& methods=*reinterpret_cast<ClientMethods*>(client+rdata+pos);
    if(methods.register_game_libraries!=reinterpret_cast<InitLua>(client+0x2bb50) ||
       methods.reset_game!=reinterpret_cast<Reset>(client+0x2fa10))return false;
    auto& l=api.lua;
    api.pushlstring=reinterpret_cast<decltype(api.pushlstring)>(client+0x488620);
    l.gettop=reinterpret_cast<decltype(l.gettop)>(client+0x487ee0);
    l.settop=reinterpret_cast<decltype(l.settop)>(client+0x487ef0);
    l.loadbuffer=reinterpret_cast<decltype(l.loadbuffer)>(client+0x48a140);
    l.pcall=reinterpret_cast<decltype(l.pcall)>(client+0x488ec0);
    l.tolstring=reinterpret_cast<decltype(l.tolstring)>(client+0x488390);
    l.pushcclosure=reinterpret_cast<decltype(l.pushcclosure)>(client+0x488790);
    l.pushstring=reinterpret_cast<decltype(l.pushstring)>(client+0x488690);
    api.flush=reinterpret_cast<decltype(api.flush)>(client+0x128590);
    api.roads=reinterpret_cast<decltype(api.roads)>(client+0x3e7d0);
    api.release_buffer=reinterpret_cast<decltype(api.release_buffer)>(client+0x1ca60);
    api.destroy=reinterpret_cast<decltype(api.destroy)>(client+0x140590);
    api.dispose=reinterpret_cast<decltype(api.dispose)>(client+0x188e20);
    api.reset_error=reinterpret_cast<decltype(api.reset_error)>(client+0x48e5f0);
    // This section contains class data, never instructions. Refuse a modified game interface.
    MEMORY_BASIC_INFORMATION mbi{};
    if(!VirtualQuery(&methods,&mbi,sizeof(mbi))||mbi.AllocationBase!=client ||
       mbi.Type!=MEM_IMAGE || mbi.Protect!=PAGE_READONLY)return false;
    DWORD original{};
    if(!VirtualProtect(&methods,sizeof(methods),PAGE_READWRITE,&original))return false;
    game_libraries=methods.register_game_libraries;
    game_reset=methods.reset_game;
    trace=logger;begin_vm=load;load_world=jump;
    methods.register_game_libraries=libraries;
    if(jump)methods.reset_game=reset;
    DWORD previous{};
    if(!VirtualProtect(&methods,sizeof(methods),original,&previous)){
        methods.register_game_libraries=game_libraries;
        methods.reset_game=game_reset;
        VirtualProtect(&methods,sizeof(methods),original,&previous);
        return false;
    }
    return true;
}
}
