#pragma once
#include "memory_budget.hpp"
#include "options.hpp"
#include "bundle_index.hpp"
#include "dstfast.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <string_view>
#include <memory>
#include <iterator>
#include <chrono>
#include <condition_variable>
#include <filesystem>
int dst_prefetch_scripts(ZipCache*);
int dst_prepare_scripts(ZipCache*,std::string&);
std::string dst_archive_digest(ZipCache*);
bool dst_matches_prepared(const ZipCache*,std::string_view) noexcept;
namespace dst768513::early {
namespace fs=std::filesystem;
// One startup opportunity per process. No Lua, renderer, Sim or logger is
// reachable from the worker. Publish the script pack after decoders join.
// Build optional directories after scripts become available on either host.
struct Slot {
    std::mutex mu;
    std::condition_variable ready;
    fs::path path;
    std::unique_ptr<ZipCache,decltype(&dst_zip_close)> archive{nullptr,dst_zip_close};
    std::string hash;
    DirectoriesRef directories;
    bool indexBundles=false;
    bool started=false,consumed=false,taken=false;
    std::atomic<bool> done{false};
    uint64_t elapsed=0,waited=0;
    bool deferred=false;
    int rc=NOT_FOUND;
};
inline Slot& state(){static auto* p=new Slot;return *p;}
inline void CALLBACK fill(PTP_CALLBACK_INSTANCE instance,void* param){
    auto& task=*static_cast<Slot*>(param);
    CallbackMayRunLong(instance);
    const auto before=GetTickCount64();
    std::unique_ptr<ZipCache,decltype(&dst_zip_close)> z{nullptr,dst_zip_close};
    int rc=FAILURE;
    std::string digest;
    try{
        z.reset(dst_zip_open(task.path.c_str(),ram_budget::baseArchive));
        if(z)rc=dst_prepare_scripts(z.get(),digest);
    }catch(...){}
    DirectoriesRef indexes;
    if(rc==OK&&task.indexBundles)try{indexes=std::make_shared<Directories>();}catch(...){}
    {
        std::lock_guard lock(task.mu);
        task.elapsed=GetTickCount64()-before;
        if(!task.consumed&&rc==OK){
            task.archive=std::move(z);task.hash=std::move(digest);
            task.directories=indexes;
        }else indexes.reset();
        task.rc=rc;task.done=true;task.ready.notify_all();
    }
    // Slot::path is fixed before submission. No mutex or Lua owner is held.
    if(indexes)indexes->build(task.path);
}
inline bool start(const fs::path& data,bool onDemand=false)try{
    if((!onDemand&&!setting("DSTFAST_EARLY",1))||!setting("LOADPROF_PACK",1))return false;
    auto& s=state();
    const auto path=(data/L"databundles/scripts.zip").make_preferred();
    {
        std::lock_guard lock(s.mu);
        if(s.started||s.consumed)return !s.consumed&&s.started&&s.path==path;
    }
    MEMORYSTATUSEX free{};free.dwLength=sizeof free;
    if(!GlobalMemoryStatusEx(&free)||free.ullAvailPhys<(1ull<<30)||fs::exists(data/L"scripts"))return false;
    DWORD attrs=GetFileAttributesW(win_path(path).c_str());
    if(!path.is_absolute()||attrs==INVALID_FILE_ATTRIBUTES||attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE))return false;
    HMODULE self{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
              reinterpret_cast<LPCWSTR>(&fill),&self))return false;
    const bool indexBundles=GetModuleHandleW(L"dontstarve_dedicated_server_nullrenderer_x64.exe")!=nullptr||
                            GetModuleHandleW(L"dontstarve_steam_x64.exe")!=nullptr;
    std::lock_guard lock(s.mu);
    if(s.started||s.consumed)return !s.consumed&&s.started&&s.path==path;
    s.path=path;s.indexBundles=indexBundles;
    return s.started=TrySubmitThreadpoolCallback(fill,&s,nullptr)!=FALSE;
}catch(...){return false;}
// The game may be ready before I/O finishes. With a caller-provided
// pending flag keep the same live request and let the engine load individual
// files in the meantime. Polls are nonblocking. Never start a second reader.
inline ZipCache* acquire(const fs::path& data,std::string& digest,Log log,
                         bool* pending=nullptr,unsigned grace=180,bool* handled=nullptr,
                         DirectoriesRef* out=nullptr){
    if(pending)*pending=false;
    if(handled)*handled=false;
    auto& s=state();
    std::unique_lock lock(s.mu);
    if(s.consumed)return nullptr;
    bool matched=s.started&&s.path==(data/L"databundles/scripts.zip").make_preferred();
    uint64_t wait=0;
    if(matched){
        const auto before=GetTickCount64();
        if(handled)*handled=true;
        if(grace&&!s.done)s.ready.wait_for(lock,std::chrono::milliseconds(grace),[&]{return s.done.load();});
        // wait_for releases mu: another VM may already have taken the result.
        if(s.consumed)return nullptr;
        wait=GetTickCount64()-before;
        s.waited+=wait;
        if(pending&&!s.done){
            *pending=s.deferred=true;
            return nullptr;
        }
        s.taken=s.done&&s.rc==OK&&s.archive;
        if(s.taken)digest=std::move(s.hash);
    }
    s.consumed=true;
    const auto taken=s.taken;
    const auto elapsed=s.elapsed;
    const auto ready=s.done.load();
    const int rc=s.rc;
    auto archive=std::move(s.archive);
    auto indexes=std::move(s.directories);
    lock.unlock();
    if(taken&&out)*out=std::move(indexes);
    if(matched&&log)log("early scripts taken=%d worker_ms=%llu wait_ms=%llu ready=%d rc=%d",
                        int(taken),elapsed,wait,int(ready),rc);
    return taken?archive.release():nullptr;
}
inline std::string counters(){
    auto& s=state();
    std::lock_guard lock(s.mu);
    return " early_started="+std::to_string(int(s.started))+" early_used="+std::to_string(int(s.taken))+
           " early_ms="+std::to_string(s.elapsed)+" early_wait_ms="+std::to_string(s.waited)+
           " early_deferred="+std::to_string(int(s.deferred));
}
inline bool host_start()try{
    if(!GetModuleHandleW(L"Injector.dll"))return false;
    wchar_t file[32768]{};
    const auto n=GetModuleFileNameW(nullptr,file,32768);
    if(!n||n>=32768)return false;
    const auto path=fs::path(file);
    if(_wcsicmp(path.filename().c_str(),L"dontstarve_steam_x64.exe")&&
       _wcsicmp(path.filename().c_str(),L"dontstarve_dedicated_server_nullrenderer_x64.exe"))return false;
    const auto bin=path.parent_path();
    return !_wcsicmp(bin.filename().c_str(),L"bin64")&&start(bin.parent_path()/L"data");
}catch(...){return false;}
}
