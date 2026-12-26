// One FrameLab module per role. Runs on the owning VM, never from DllMain.
#include "client768513.hpp"
#include "jit_api.hpp"
#include "build_select.hpp"
#include "vm_owner.hpp"
#include "load_metrics.hpp"
#include "lifecycle.hpp"
#include <optional>
#include <cstdarg>
#include <cstdio>
#include "options.hpp"
#include "profiler.hpp"
#include "stream.hpp"
#include "early.hpp"
#ifndef FL_LOADING_CLIENT
#include "shard_gate.hpp"
#endif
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
bool known_animation(std::string_view){return false;}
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
    return fl_current_build() ? Compatibility::native : Compatibility::portable;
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
    if(cfg.join){
        fl8::Timer timer(fl8::Join);
        timer.done(dst768513::early::host_start());
    }
#ifdef FL_LOADING_CLIENT
    if(cfg.join&&cfg.assets)hint_bundles(bundles,cfg.mb,false);
    auto grade=requested_layout();
    layout=grade==Compatibility::native?fl_build_label():label(grade);
    const auto policy=fl8::plan({bool(cfg.join),bool(cfg.jump),bool(cfg.assets)},
                                grade==Compatibility::loader,grade==Compatibility::native);
    {
        std::optional<fl8::Timer> timer;
        if(cfg.jump)timer.emplace(fl8::Transfer);
        bool registered=false;
        if(policy.transfer){
            try {registered=dst12_jump_registration()->init(&host)==OK;}
            catch(...) {trace("Transfer registration unavailable");}
        }
        if(policy.callbacks(registered))
            earlyCallbacks=enable(trace,policy.early?dst12_setup_vm:idle,
                                  registered?dst12_jump_world:nullptr);
        jumping=policy.active(earlyCallbacks,registered).transfer;
        if(timer)timer->result(!policy.transfer?-2:jumping?1:-1);
    }
    if(policy.active(earlyCallbacks,jumping).resources){
        fl8::Timer timer(fl8::Assets);
        int rc=dst12_warm_bundles(bundles.c_str());
        trace("Resource prefetch returned %d",rc);
        timer.result(rc==OK?1:rc==BUSY?2:-1);
        assets=rc==OK||rc==BUSY;
    }
    if(!(diagnostics::features.load()&1u))cancel_prime();
#else
    // The server has no render loader. Still report its verified host identity
    // so the Lua owner can distinguish a VM bind failure from an unknown build.
    layout=fl_build_label();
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
    if(!fl8::accepts_loader_vm(L)||configured||!GetModuleHandleW(L"Injector.dll")||!dstjit::ready()||!dstjit::api.pushboolean||
       GetModuleHandleW(L"plugin_framelab.dll")||GetModuleHandleW(L"loadprof.dll")||GetModuleHandleW(L"fastjump.dll"))return 0;
    #ifdef FL_LOADING_CLIENT
    if(!GetModuleHandleW(L"dontstarve_steam_x64.exe"))return 0;
    #else
    if(!GetModuleHandleW(L"dontstarve_dedicated_server_nullrenderer_x64.exe"))return 0;
    #endif
    scriptWorkers.store(std::max(1u,number(L,1,2,8)));
    fl8::Timer timer(fl8::Warm);
    const bool started=dst768513::early::host_start();
    timer.done(started);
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
#ifndef FL_LOADING_CLIENT
extern "C" bool fl_server_pack_stage(lua_State*) noexcept;
extern "C" bool fl_server_pack_ready(lua_State*) noexcept;
static int finish_server_pack(lua_State* L) noexcept {
    if(!L || !dstjit::ready())return 0;
    dstjit::api.pushboolean(L,fl_server_pack_ready(L));
    return 1;
}
#endif
DST_EXPORT int luaopen_framelab_loading(lua_State* L)try{
    // start_loading precedes the native entry. Reject a foreign VM before
    // config, owns, cache or pending handoff state can be changed.
    if(!fl8::accepts_loader_vm(L)||!GetModuleHandleW(L"Injector.dll")||!dstjit::ready())return 0;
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
#ifndef FL_LOADING_CLIENT
    bool handoff=false;
#endif
    if(cfg.join){
        fl8::Timer timer(fl8::Bind);
        owns=attach(L);
#ifndef FL_LOADING_CLIENT
        if(owns.load() && fl_server_pack_stage(L)) {
            // Legacy loaders don't request a handoff. Keep their timing.
            handoff=dstjit::api.lua.gettop(L)>=7 && number(L,7,0,1)==1;
            if(!handoff)fl_server_pack_ready(L);
        }
#endif
        timer.done(owns.load());
    }
    char state[192]{};
    std::snprintf(state,sizeof state,"join=%d jump=%d early=%d assets_requested=%d workers=%u ram_mb=%u profile=%d layout=%s",
        int(owns.load()),int(jumping),int(earlyCallbacks&&cfg.join),int(assets),assets?cfg.workers:0,
        assets?cfg.mb:0,int(dst768513::profile::active()),layout);
    trace("V8 %s",state);
    const auto answers=respond(L,state,requested);
#ifndef FL_LOADING_CLIENT
    if(handoff) {
        if(answers==1)dstjit::api.lua.pushstring(L,"");
        dstjit::api.lua.pushcclosure(L,finish_server_pack,0);
        return 3;
    }
#endif
    return answers;
}catch(...){trace("Loading unavailable for current VM");return 0;}


#ifndef FL_LOADING_CLIENT
// Single owner per server interpreter. Closing the correct VM always drops
// both events, including when a world failed to initialize.
namespace {
using namespace fl8::shards;
struct LocalPair {
    Key key;
    Gate gate;
    lua_State* vm=nullptr;
    bool once=false;
    void close() noexcept {
        gate.release();vm=nullptr;key={};once=false;
    }
};
LocalPair& local_pair(){static LocalPair pair;return pair;}
int notify_pair(lua_State* L) noexcept try {
    auto& p=local_pair();
    if(!L || L!=p.vm || dstjit::api.lua.gettop(L)!=1)return 0;
    size_t n=0;
    const char* input=dstjit::api.lua.tolstring(L,1,&n);
    if(!input)return 0;
    const std::string_view command(input,n);
    if(p.key.side==Side::master){
        if(command=="post")p.gate.post.notify();
        else if(command=="loaded" && !p.once){
            // Do not close the pair until the usual tick or VM teardown.
            // Late arrivals can observe both already-signalled handles.
            p.once=true;
            p.gate.tick.notify();
            trace("P13 pair master=loaded");
        }
        else if(command=="tick" || command=="cancel"){
            p.close();
            trace("P5 pair master=%s",command=="tick"?"tick":"cancelled");
        }
    }else if(command=="cancel"){
        p.close();
    }else if(p.key.side==Side::caves && command=="await" && !p.once) {
        p.once=true;
        const auto result=Gate::rendezvous(p.key);
        trace("P5 pair caves=%s wait_ms=%llu",result.status,result.elapsed);
        p.close();
    }
    return 0;
} catch(...) {local_pair().close();return 0;}
}
extern "C" void fl_server_pair_close(lua_State* L) noexcept{
    if(L && local_pair().vm==L)local_pair().close();
}
DST_EXPORT int luaopen_framelab_pair(lua_State* L)try{
    if(!fl8::accepts_loader_vm(L) || !configured || inactive || !cfg.join || !owns.load() ||
        !flprofile::has(fl_current_build(),FL_CAP_SHARDS) || !setting("FRAMELAB_SHARD_SYNC",1) ||
        !dstjit::ready() || !GetModuleHandleW(L"lua51DS.dll") ||
        !GetModuleHandleW(L"dontstarve_dedicated_server_nullrenderer_x64.exe"))return 0;
    auto& p=local_pair();
    if(p.vm)return 0;
    wchar_t exe[32768]{};
    if(auto n=GetModuleFileNameW(nullptr,exe,32768);!n || n>=32768)return 0;
    auto key=identify(GetCommandLineW(),exe);
    if(key.side==Side::none || (key.side==Side::master && !p.gate.prepare(key)))return 0;
    p.vm=L;
    p.key=std::move(key);
    const bool master=p.key.side==Side::master;
    dstjit::api.lua.pushstring(L,master?"Master":"Caves");
    dstjit::api.lua.pushcclosure(L,notify_pair,0);
    trace("P5 pair open=%s",master?"Master":"Caves");
    return 2;
} catch(...) {fl_server_pair_close(L);return 0;}
#endif

extern "C" double fl_loader_metric(int key){ return fl8::read(key); }
