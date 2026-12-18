// fastjump.dll · metadata and the native-to-Lua call from FUN_1800028b0.
#include "bridge.hpp"
#include "fastjump.inc"
#include "plugin_inventory.inc"
#include <atomic>
#include "native_paths.hpp"
namespace {
constexpr PluginInfo metadata{"fastjump","快速跳转","1.2"};
std::atomic<const HostV2*> host{nullptr};
// Optional developer override. Never auto-read a stale Workshop script next to
// this DLL. Read fresh text on every activation and let the owning VM compile it.
bool external_source(std::string& text,Log log) try {
    const std::wstring file; // FrameLab only loads the embedded source.
    if(file.empty())return false;
    dstfiles::ReadFileLock lock;
    if(lock.read(dstfiles::local_path(file),8u<<20,text)){
        if(text.starts_with("\xef\xbb\xbf"))text.erase(0,3);
        if(!text.empty() && text.find('\0')==text.npos && text.find('\x1b')==text.npos)return true;
    }
    if(log)log("FASTJUMP_LUA: not a readable Lua source (limit 8 MiB), using embedded script");
    return false;
} catch(...) {if(log)log("FASTJUMP_LUA: read failed, using embedded script");return false;}
}
// Both entry points use the same compiler and the same six-argument contract.
// The caller supplies a valid Lua state/API. Leave one function or one error.
int dstfast_jump_chunk(lua_State* L,const Lua51* a,Log log) {
    std::string source;
    if(external_source(source,log)){
        const int top=a->gettop(L);
        if(!a->loadbuffer(L,source.data(),source.size(),"@fastjump.lua")){
            if(log)log("FASTJUMP_LUA: using external source (%zu bytes)",source.size());
            return 0;
        }
        const char* msg=a->tolstring(L,-1,nullptr);
        if(log)log("FASTJUMP_LUA: compilation failed, using embedded script: %s",msg?msg:"Lua error");
        a->settop(L,top);
    }
    return a->loadbuffer(L,scripts::fastjump,sizeof(scripts::fastjump)-1,"@fastjump.lua");
}
DST_EXPORT const PluginInfo* dst_plugin_get_info(){return &metadata;}
DST_EXPORT int dst_plugin_init(const HostV2* h){
    if(!h || h->abi!=2 || !h->log) return INVALID;
    host.store(h);
    return OK;
}
DST_EXPORT int dst_fastjump_attach(lua_State* L,const Lua51* a,const WorldAPI* world) {
    const auto* h=host.load();
    if(!L||!api_ok(a)||!h||!world||!world->flush_entities||!world->clear_roads||
       !world->clear_collision_meshes||!world->clear_lua_error) return INVALID;
    Frame f(L,a,h->log);
    const char* text=h->inventory?h->inventory():nullptr;
    if(has_text(text)) {
        // Version UI is optional. A menu failure must not suppress fastjump.
        f.run(scripts::plugin_inventory,"@plugin_inventory.lua",[&](){
            a->pushstring(L,text);return 1;
        });
    }
    // The host owns actual world resources. Keep the original argument order.
    // The LuaJIT module and the native game callbacks may see the same VM.
    // Mark only after the selected entry has compiled. Keep the marker if the
    // script raises, because a partial installation cannot be rolled back.
    static constexpr char install[]=R"LUA(
        local entry,flush,roads,meshes,clear,mode,status=...
        local reg=type(debug)=="table" and type(debug.getregistry)=="function" and debug.getregistry()
        if type(reg)=="table" then
            if rawget(reg,"DSTFastJumpV3") then return end
            rawset(reg,"DSTFastJumpV3",true)
        end
        entry(flush,roads,meshes,clear,mode,status)
    )LUA";
    a->settop(L,f.top);
    if(a->loadbuffer(L,install,sizeof(install)-1,"=fastjump_install"))return f.error("fastjump_install");
    if(dstfast_jump_chunk(L,a,h->log))return f.error("@fastjump.lua");
    a->pushcclosure(L,world->flush_entities,0);
    a->pushcclosure(L,world->clear_roads,0);
    a->pushcclosure(L,world->clear_collision_meshes,0);
    a->pushcclosure(L,world->clear_lua_error,0);
    a->pushstring(L,world->debug?world->debug:"");
    a->pushstring(L,world->address_status?world->address_status:"");
    // Never retry a runtime error: the script may have partially installed callbacks.
    if(a->pcall(L,7,0,0))return f.error("@fastjump.lua");
    return OK;
}

DST_EXPORT const Registration* dst12_jump_registration(){
    static const Registration r{"fastjump.dll",dst_plugin_get_info,dst_plugin_init};
    return &r;
}
#include "client768513.hpp"
namespace dst768513 { int start(Simulation*,const Game*,Log); }
DST_EXPORT int dst12_jump_world(dst768513::Simulation* s,const dst768513::Game* g) {
    auto h=host.load();if(!h)return INVALID;
    return dst768513::start(s,g,h->log);
}
