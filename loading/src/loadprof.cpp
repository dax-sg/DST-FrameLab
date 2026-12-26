#include "work_budget.hpp"
// loadprof.dll · Lua feature detection, translation wrappers and bytecode cache.
// The host supplies Lua functions from its own VM, and calls here on that VM thread.
#include "bridge.hpp"
#include "profiler.hpp"
#include "stream.hpp"
#include "diagnostics.hpp"
#include "lookup_path.hpp"
#include <memory>
#include <mutex>
#include "options.hpp"
#include "plugin_inventory.inc"
#include "runtime_probe.inc"
#include "po_cache.inc"
#include "tailcall_note.inc"
#include <atomic>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>

namespace {
constexpr PluginInfo metadata{"fastjoin","快速进服","1.2"};
std::atomic<const HostV2*> host{nullptr};
}
const HostV2* dst12_active_host(){return host.load();}
DST_EXPORT const PluginInfo* dst_plugin_get_info(){return &metadata;}
DST_EXPORT int dst_plugin_init(const HostV2* h) {
    if(!h || h->abi!=2 || !h->log)return INVALID;
    host.store(dst768513::profile::init(h));
    return OK;
}

int dst_attach_features(lua_State* L,const Lua51* a,const LoadAPI* opt,int* jit,bool showInventory) {
    auto* h=host.load();
    if(!L||!api_ok(a)||!h||!jit)return INVALID;
    if(opt && bool(opt->po_load)!=bool(opt->po_store))return INVALID;
    Frame frame(L,a,h->log);
    if(showInventory&&h->inventory) {
        auto text=h->inventory();
        if(has_text(text)) frame.run(scripts::plugin_inventory,"@plugin_inventory.lua",[&]{
            a->pushstring(L,text);return 1;
        });
    }
    int rc=frame.run(scripts::runtime_probe,"=loadprof_runtime_probe",[]{return 0;},jit);
    if(rc!=OK)return rc;
    // DS deliberately hides the global jit table while opening main.lua.
    // Its host logger supplies a tail-mode observer for the VM even then.
    // Never require jit.util, change jit.status() or enable bytecode here.
    const bool gameDS=GetModuleHandleW(L"lua51DS.dll")||GetModuleHandleW(L"lua51DS_gengc.dll");
    if((*jit||gameDS) && opt && opt->tailcall_note) {
        rc=frame.run(scripts::tailcall_note,"=tailcall_note",[&]{
            a->pushcclosure(L,opt->tailcall_note,0);return 1;
        });
        if(rc!=OK)return rc;
    }
    if(opt && opt->po_load) {
        return frame.run(scripts::po_cache,"=po_cache",[&]{
            a->pushcclosure(L,opt->po_load,0);
            a->pushcclosure(L,opt->po_store,0);
            return 2;
        });
    }
    return OK;
}

DST_EXPORT int dst_loadprof_attach(lua_State* L,const Lua51* a,const LoadAPI* opt,int* jit){
    return dst_attach_features(L,a,opt,jit,true);
}
namespace {
struct Chunk {
    std::string name,source,bytecode;
    size_t size()const{return name.size()+source.size()+bytecode.size();}
};
struct Dump {
    size_t left;
    std::string data;
};
int save_part(lua_State*,const void* p,size_t n,void* arg) {
    auto& w=*static_cast<Dump*>(arg);
    if(n>w.left)return 1;
    try{w.data.append(static_cast<const char*>(p),n);w.left-=n;return 0;}
    catch(...){return 1;}
}
}
struct ScriptCache {
    lua_State* L;
    Lua51 a;
    size_t budget,used=0;
    std::list<Chunk> recent;
    std::unordered_map<std::string,std::list<Chunk>::iterator> index;
    void drop(std::list<Chunk>::iterator it) {
        used-=it->size();
        index.erase(it->name);
        recent.erase(it);
    }
};
DST_EXPORT ScriptCache* dst_script_open(lua_State* L,const Lua51* a,size_t budget) try {
    if(!L||!api_ok(a)||!a->dump)return nullptr;
    return new ScriptCache{L,*a,budget,0,{},{}};
} catch(...) {return nullptr;}
DST_EXPORT void dst_script_close(ScriptCache* c){delete c;}

// Keep chunks inside the originating VM's session. An exact source comparison
// invalidates stale entries even if file size and timestamp are unchanged.
DST_EXPORT int dst_script_load(ScriptCache* c,const char* name,const char* source,
                               size_t size,int* hit) {
    if(!c||!has_text(name)||!source||!hit)return INVALID;
    *hit=0;
    if(size && static_cast<unsigned char>(source[0])==0x1b)return BAD_DATA;
    auto& a=c->a;auto L=c->L;int top=a.gettop(L);
    try{
        auto found=c->index.find(name);
        if(found!=c->index.end()) {
            auto it=found->second;
            if(it->source.size()==size && !std::memcmp(it->source.data(),source,size)) {
                if(!a.loadbuffer(L,it->bytecode.data(),it->bytecode.size(),name)){
                    c->recent.splice(c->recent.begin(),c->recent,it);
                    *hit=1;return OK;
                }
                a.settop(L,top);
            }
            c->drop(it);
        }
        if(a.loadbuffer(L,source,size,name)) {
            a.settop(L,top);return SCRIPT_ERROR;
        }
        const size_t n=std::strlen(name);
        if(size>=c->budget || n>=c->budget-size)return OK;
        Dump w{c->budget-size-n,{}};
        if(a.dump(L,save_part,&w)||w.data.empty())return OK;
        Chunk chunk{std::string(name),std::string(source,size),std::move(w.data)};
        while(!c->recent.empty() && chunk.size()>c->budget-c->used)
            c->drop(std::prev(c->recent.end()));
        c->recent.emplace_front(std::move(chunk));
        try {c->index.emplace(c->recent.front().name,c->recent.begin());}
        catch(...) {c->recent.pop_front();throw;}
        c->used+=c->recent.front().size();
        return OK;
    } catch(...) {
        a.settop(L,top);return FAILURE;
    }
}

// Fixed DST bundle prefetch. Native ZIP consumption is in engine768513.cpp.
#include <windows.h>
#include <filesystem>
#include <chrono>
DST_EXPORT const Registration* dst12_prof_registration(){
    static const Registration r{"loadprof.dll",dst_plugin_get_info,dst_plugin_init};
    return &r;
}
#ifdef FL_LOADING_CLIENT
namespace {
bool warm(const std::filesystem::path& path, uint64_t& left) {
    const auto name=dst768513::win_path(path);
    auto attrs=GetFileAttributesW(name.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES||attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))return false;
    HANDLE file=CreateFileW(name.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};
    const bool valid=GetFileSizeEx(file,&size) && size.QuadPart>0 && uint64_t(size.QuadPart)<=left;
    HANDLE mapping=valid?CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr):nullptr;
    CloseHandle(file);
    if(!mapping)return false;
    void* view=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
    CloseHandle(mapping);
    if(!view)return false;
    WIN32_MEMORY_RANGE_ENTRY range{view,static_cast<SIZE_T>(size.QuadPart)};
    const bool result=PrefetchVirtualMemory(GetCurrentProcess(),1,&range,0)!=FALSE;
    UnmapViewOfFile(view);
    if(result)left-=uint64_t(size.QuadPart);
    return result;
}
}
namespace dst768513 {
namespace {
struct Hints {
    std::mutex mu;
    fs::path dir;
    unsigned mb=0;
    bool early=false,started=false;
    std::atomic<uint64_t> n{0},bytes{0},elapsed{0};
    std::atomic<bool> done{false};
};
Hints& hint_state(){static auto* s=new Hints;return *s;}
std::string hint_counters(){
    auto& s=hint_state();
    return " hints_early="+std::to_string(int(s.early))+" hint_files="+std::to_string(s.n.load())+
           " hint_bytes="+std::to_string(s.bytes.load())+" hint_ms="+std::to_string(s.elapsed.load())+
           " hints_done="+std::to_string(int(s.done.load()));
}
void CALLBACK advise(PTP_CALLBACK_INSTANCE instance,void* ptr){
    CallbackMayRunLong(instance);
    auto& s=*static_cast<Hints*>(ptr);
    auto start=GetTickCount64();
    try{
        // scripts.zip is already owned by early.hpp. The other data bundles
        // get OS cache hints only. Small shader and UI inputs precede bulk I/O.
        uint64_t left=std::min(144u,s.mb)*uint64_t(1<<20);
        auto file=[&](const wchar_t* name){
            work::Lease lane(work::Kind::Hints);
            auto before=left;
            if(warm(s.dir/name,left)){++s.n;s.bytes+=before-left;}
        };
        file(L"shaders.zip");file(L"bigportraits.zip");
        if(s.early&&native_layout()&&setting("DSTFAST_PRIME",1))prime_stream(s.dir.parent_path(),s.mb);
        file(L"images.zip");file(L"fonts.zip");file(L"anim_dynamic.zip");
        file(L"klump.zip");file(L"databundles.zip");
    }catch(...){}
    s.elapsed=GetTickCount64()-start;
    s.done=true;
    if(s.early)expire_prime();
}
}
bool hint_bundles(const fs::path& dir,unsigned mb,bool early) noexcept try{
    if(mb<64||mb>512||!dir.is_absolute()||!path_index::ordinary_dir(dir)||
       !setting("DSTFAST_HINTS",1))return false;
    auto& s=hint_state();
    std::lock_guard guard(s.mu);
    if(s.started)return s.dir==dir;
    MEMORYSTATUSEX m{};m.dwLength=sizeof m;
    if(!GlobalMemoryStatusEx(&m)||m.ullAvailPhys<(2304ull<<20))return false;
    HMODULE self{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(&advise),&self))return false;
    s.dir=dir;s.mb=mb;s.early=early;
    if(!TrySubmitThreadpoolCallback(advise,&s,nullptr))return false;
    s.started=true;
    diagnostics::hints=hint_counters;
    return true;
}catch(...){return false;}
}
#endif
DST_EXPORT int dst12_warm_bundles(const wchar_t* dir) try {
    if(!dir || !*dir)return INVALID;
    const auto* h=host.load();
    if(!h)return INVALID;
#ifdef FL_LOADING_CLIENT
    const std::filesystem::path path(dir);
    auto started=dst768513::hint_bundles(path,dst768513::setting("DSTFAST_RAM_MB",256,512),false);
    dst768513::start_resources(path.parent_path(),h->log);
    return started?OK:BUSY;
#else
    return INVALID;
#endif
} catch(...) {return FAILURE;}
#include "early.hpp"
DST_EXPORT int dstfast_early_game(){return dst768513::early::host_start()?OK:FAILURE;}
#include "client768513.hpp"
namespace dst768513 {int begin_cache(Simulation*,const Game*,const HostV2*,bool);}
DST_EXPORT int dst12_setup_vm(dst768513::Simulation* s,const dst768513::Game* g) {
    if(!s||!g||!host.load())return INVALID;
    return dst768513::begin_cache(s,g,host.load(),true);
}
