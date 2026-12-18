// One FrameLab module per role. Runs on the owning VM, never from DllMain.
#include "client768513.hpp"
#include "jit_api.hpp"
#include <cstdarg>
#include <cstdio>
#include "options.hpp"
#include "profiler.hpp"
#include "stream.hpp"
#include "early.hpp"
#include "diagnostics.hpp"
#include <algorithm>
#include <atomic>
#include <charconv>
#include <filesystem>
#include <string>
#ifdef FL_LOADING_CLIENT
#include "compat.hpp"
extern "C" const Registration* dst12_jump_registration();
extern "C" int dst12_setup_vm(dst768513::Simulation*,const dst768513::Game*);
extern "C" int dst12_jump_world(dst768513::Simulation*,const dst768513::Game*);
extern "C" int dst12_warm_bundles(const wchar_t*);
#else
// No client simulation, graphics, audio, or world bindings in the server DLL.
namespace dst768513 {
void stream_report(const char*) noexcept {}
bool known_animation(const std::string&){return false;}
void start_resources(const std::filesystem::path&,Log){}
}
#endif
const HostV2* dst12_active_host();
namespace dst768513 {
int begin_cache(Simulation*,const Game*,const HostV2*,bool);
}
namespace {
namespace fs=std::filesystem;
using namespace dst768513;
struct Config {
    unsigned join=0,jump=0,assets=0,workers=2,mb=256,profile=0;
};
Config cfg, first_request;
// Early I/O can overlap the main Lua callback. Only the worker count is
// shared with the pack thread, the other options belong to the owner VM.
std::atomic<unsigned> scriptWorkers{2};
const char* layout="public-lua";
std::atomic<bool> owns{false};
std::string directory;
HostV2 host{};
bool configured=false,earlyCallbacks=false,jumping=false,assets=false;
const char* inactive=nullptr;

void trace(const char* fmt,...){
    char line[1536]{};
    va_list args;va_start(args,fmt);
    std::vsnprintf(line,sizeof line,fmt,args);va_end(args);
    std::fprintf(stderr,"[FrameLabLoading] %s\n",line);
}
unsigned number(lua_State* L,int i,unsigned def,unsigned limit){
    size_t n=0;const char* s=dstjit::api.lua.tolstring(L,i,&n);
    if(!s||!n||n>6)return def;
    unsigned value=0;
    auto result=std::from_chars(s,s+n,value);
    return result.ec==std::errc()&&result.ptr==s+n&&value<=limit?value:def;
}
#ifdef FL_LOADING_CLIENT
// Fingerprint the process image once, with no dependence on the current Lua
// state or on which of the I/O and owner threads reaches it first.
Compatibility actual_layout() noexcept{
    static const auto result=[]()noexcept{
        try{
            wchar_t path[32768]{};
            DWORD n=GetModuleFileNameW(nullptr,path,32768);
            if(n&&n<32768&&GetModuleHandleW(nullptr)==GetModuleHandleW(L"dontstarve_steam_x64.exe"))
                return classify_client(path);
        }catch(...){}
        return Compatibility::portable;
    }();
    return result;
}
Compatibility requested_layout() noexcept{
    return setting("DSTFAST_PORTABLE",0)?Compatibility::portable:actual_layout();
}
int idle(Simulation*,const Game*){return OK;}
#endif
Config read_request(lua_State* L){
    return {number(L,1,1,1),number(L,2,0,1),number(L,3,1,1),
            number(L,4,2,8),number(L,5,256,512),number(L,6,0,1)};
}
// Compare requests, not derived runtime capabilities. A missing archive or
// disabled profiler is not a change of user settings. Never re-install hooks
// in a second Lua VM. Preserve the existing first return value verbatim.
int respond(lua_State* L,const char* status,const Config& next){
    std::string changed;
    auto compare=[&](unsigned a,unsigned b,const char* key){
        if(a!=b){if(!changed.empty())changed+=',';changed+=key;}
    };
    compare(first_request.join,next.join,"FastJoin");
#ifdef FL_LOADING_CLIENT
    compare(first_request.jump,next.jump,"FastJump");
    compare(first_request.assets,next.assets,"FastAssets");
    compare(first_request.workers,next.workers,"FastWorkers");
    compare(first_request.mb,next.mb,"FastMemory");
#endif
    compare(first_request.profile,next.profile,"FastProfile");
    dstjit::api.lua.pushstring(L,status);
    if(changed.empty())return 1;
    dstjit::api.lua.pushstring(L,changed.c_str());
    return 2;
}
const char* start(const Config& requested){
    if(GetModuleHandleW(L"plugin_framelab.dll"))return "duplicate-framelab";
    if(GetModuleHandleW(L"loadprof.dll")||GetModuleHandleW(L"fastjump.dll"))
        return "standalone-present";
    cfg=requested;
    wchar_t exe[32768]{};
    DWORD n=GetModuleFileNameW(nullptr,exe,32768);
    if(!n||n>=32768)return "host-unavailable";
    const fs::path path(exe);
#ifdef FL_LOADING_CLIENT
    if(_wcsicmp(path.filename().c_str(),L"dontstarve_steam_x64.exe"))return "wrong-host";
#else
    if(_wcsicmp(path.filename().c_str(),L"dontstarve_dedicated_server_nullrenderer_x64.exe"))return "wrong-host";
    cfg.jump=cfg.assets=0;
#endif
    if(!cfg.join&&!cfg.jump)return "disabled";
    scriptWorkers.store(cfg.workers?cfg.workers:2);
    auto bin=path.parent_path();
    auto bundles=bin.parent_path()/L"data/databundles";
    if(!fs::is_regular_file(bundles/L"scripts.zip"))return "no-scripts";
    if(fs::exists(bin.parent_path()/L"data/scripts")||!setting("LOADPROF_PACK",1))cfg.join=0;
    if(!cfg.join&&!cfg.jump)return "loose-scripts";
    HMODULE pinned{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&host),&pinned))return "pin-failed";
    const auto u=bin.u8string();
    directory.assign(reinterpret_cast<const char*>(u.data()),u.size());
    host={2,"FrameLab",directory.c_str(),directory.c_str(),trace,nullptr};
    if(dst_plugin_init(&host)!=OK)return "initialization-failed";
    if(cfg.join)dst768513::early::host_start();
#ifdef FL_LOADING_CLIENT
    if(cfg.join&&cfg.assets)hint_bundles(bundles,cfg.mb,false);
    auto grade=requested_layout();
    layout=label(grade);
    if(grade!=Compatibility::portable){
        bool jump=grade==Compatibility::native&&cfg.jump&&dst12_jump_registration()->init(&host)==OK;
        earlyCallbacks=enable(trace,cfg.join?dst12_setup_vm:idle,jump?dst12_jump_world:nullptr);
        jumping=earlyCallbacks&&jump;
        if(grade==Compatibility::native&&earlyCallbacks&&cfg.join&&cfg.assets){
            int rc=dst12_warm_bundles(bundles.c_str());
            trace("Resource prefetch returned %d",rc);
            assets=true;
        }
    }
    if(!(diagnostics::features.load()&1u))cancel_prime();
#endif
    return nullptr;
}
// Report ownership only for a loader installed into this VM. Future client
// VMs may have already passed the strict loader phase before plugin_main.
bool installed(lua_State* L){
    auto& api=dstjit::api.lua;
    const int top=api.gettop(L);
    constexpr char check[]="local r=debug and debug.getregistry and debug.getregistry() "
        "return (r and r.DSTFastLoadV3 and r.DSTFastLoadV3==kleiloadlua) and '1' or '0'";
    bool ok=false;
    if(!api.loadbuffer(L,check,sizeof(check)-1,"=fl_loader_state")&&!api.pcall(L,0,1,0)){
        auto p=api.tolstring(L,-1,nullptr);ok=p&&*p=='1';
    }
    api.settop(L,top);return ok;
}
bool attach(lua_State* L){
    if(installed(L))return true;
    Simulation vm{};vm.lua=L;
    Game g{};g.lua=dstjit::api.lua;g.pushlstring=dstjit::api.pushlstring;
    return begin_cache(&vm,&g,dst12_active_host(),false)==OK&&installed(L);
}
}
#ifdef FL_LOADING_CLIENT
bool dst768513::native_layout() noexcept{return requested_layout()==Compatibility::native;}
extern "C" int fl_verified_layout(void){return int(actual_layout()==Compatibility::native);}
#endif
namespace dst768513 {
unsigned config_value(const char* key,unsigned maximum){
    if(!std::strcmp(key,"DSTFAST_WORKERS"))return scriptWorkers.load();
    if(!std::strcmp(key,"DSTFAST_ASSETS"))return cfg.join&&cfg.assets;
    if(!std::strcmp(key,"DSTFAST_RAM_MB"))return cfg.mb;
    if(!std::strcmp(key,"FL_LOADING_PROFILE"))return cfg.profile;
    return maximum+1;
}
}
extern "C" int fl_loading_owns_zip(void){return int(owns.load());}
// This optional entry starts a read-only script preload. No simulation,
// native renderer or world callbacks are changed before the service callback.
DST_EXPORT int luaopen_framelab_prewarm(lua_State* L)try{
    if(!L||configured||!GetModuleHandleW(L"Injector.dll")||!dstjit::ready()||!dstjit::api.pushboolean||
       GetModuleHandleW(L"plugin_framelab.dll")||GetModuleHandleW(L"loadprof.dll")||GetModuleHandleW(L"fastjump.dll"))return 0;
    #ifdef FL_LOADING_CLIENT
    if(!GetModuleHandleW(L"dontstarve_steam_x64.exe"))return 0;
    #else
    if(!GetModuleHandleW(L"dontstarve_dedicated_server_nullrenderer_x64.exe"))return 0;
    #endif
    scriptWorkers.store(std::max(1u,number(L,1,2,8)));
    const bool started=dst768513::early::host_start();
#ifdef FL_LOADING_CLIENT
    if(started&&number(L,2,0,1)){
        wchar_t path[32768]{};
        DWORD n=GetModuleFileNameW(nullptr,path,32768);
        if(n&&n<32768)hint_bundles(fs::path(path).parent_path().parent_path()/L"data/databundles",
                                    number(L,3,256,512),true);
    }
#endif
    dstjit::api.pushboolean(L,started);
    return 1;
}catch(...){return 0;}
DST_EXPORT int luaopen_framelab_loading(lua_State* L)try{
    if(!L||!GetModuleHandleW(L"Injector.dll")||!dstjit::ready())return 0;
    const Config requested=read_request(L);
    if(!configured){
        configured=true;
        first_request=requested;
        inactive="failed";
        inactive=start(requested);
#ifdef FL_LOADING_CLIENT
        if(inactive)cancel_prime();
#endif
    }
    if(inactive)return respond(L,inactive,requested);
    owns=cfg.join&&attach(L);
    char state[192]{};
    std::snprintf(state,sizeof state,"join=%d jump=%d early=%d assets_requested=%d workers=%u ram_mb=%u profile=%d layout=%s",
        int(owns.load()),int(jumping),int(earlyCallbacks&&cfg.join),int(assets),assets?cfg.workers:0,
        assets?cfg.mb:0,int(dst768513::profile::active()),layout);
    trace("V6 %s",state);
    return respond(L,state,requested);
}catch(...){trace("Loading unavailable for current VM");return 0;}

