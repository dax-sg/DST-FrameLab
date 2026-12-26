#pragma once
#include <windows.h>
#include <shellapi.h>
#include <array>
#include <algorithm>
#include <string>
#include <string_view>
#include <cstdint>
#include "ram_store.hpp"

// Only a hint between two local dedicated processes. No IPC payload, port
// probes, files, settings changes, or new threads. Both shards load in
// parallel. A secondary can wait once, before the first connection only.
namespace fl8::shards {
enum class Side { none, master, caves };
struct Key {
    Side side=Side::none;
    std::wstring name;
};
inline Key identify(const wchar_t* command, const wchar_t* image) {
    if(!command || !*command || !image || !*image)return {};
    struct Args {
        int count=0;
        wchar_t** list=nullptr;
        ~Args(){ if(list)LocalFree(list); }
    } a;
    a.list=CommandLineToArgvW(command,&a.count);
    if(!a.list || a.count<5)return {};
    constexpr const wchar_t* fields[]={L"-shard",L"-cluster",L"-conf_dir",
        L"-persistent_storage_root",L"-ownerdir"};
    std::array<std::wstring,5> values{};
    for(int i=1;i<a.count;++i){
        for(size_t k=0;k<values.size();++k){
            const auto n=wcslen(fields[k]);
            if(_wcsnicmp(a.list[i],fields[k],n)!=0)continue;
            if(a.list[i][n] || !values[k].empty() || ++i>=a.count ||
                !*a.list[i] || a.list[i][0]==L'-')return {};
            values[k]=a.list[i];
            break;
        }
    }
    const auto side=!_wcsicmp(values[0].c_str(),L"Master")?Side::master:
                    !_wcsicmp(values[0].c_str(),L"Caves")?Side::caves:Side::none;
    if(side==Side::none || values[1].empty() || values[1]==L"." || values[1]==L".." ||
        values[1].find_first_of(L"\\/:")!=values[1].npos)return {};
    // Exact matches only. Different roots, game copies and clusters do not
    // share a hint. Command line secrets and cluster keys are never used.
    std::wstring key(image);
    for(size_t i=1;i<values.size();++i){key.push_back(0);key+=values[i];}
    const auto digest=dst768513::ram::digest({reinterpret_cast<const char*>(key.data()),key.size()*sizeof(wchar_t)});
    if(digest.size()!=32)return {};
    std::wstring name=L"Local\\FrameLab-P5-";
    for(unsigned char c:digest){
        constexpr wchar_t alphabet[]=L"0123456789abcdef";
        name+=alphabet[c>>4];name+=alphabet[c&15];
    }
    return {side,std::move(name)};
}
struct Event {
    HANDLE handle=nullptr;
    Event()=default;
    Event(const Event&)=delete;
    Event& operator=(const Event&)=delete;
    ~Event(){close();}
    void close() noexcept {
        if(handle){CloseHandle(handle);handle=nullptr;}
    }
    bool create(const wchar_t* name) noexcept {
        SetLastError(ERROR_SUCCESS);
        handle=CreateEventW(nullptr,TRUE,FALSE,name);
        if(handle && GetLastError()!=ERROR_ALREADY_EXISTS)return true;
        close();return false;
    }
    bool open(const wchar_t* name) noexcept {
        handle=OpenEventW(SYNCHRONIZE,FALSE,name);
        return handle!=nullptr;
    }
    void notify() noexcept { if(handle)SetEvent(handle); }
};
struct Result {
    const char* status;
    ULONGLONG elapsed;
};
constexpr DWORD limit_ms=2300;
constexpr DWORD tick_grace_ms=140;
struct Gate {
    Event post,tick;
    void release() noexcept {
        // Also release waiters if a VM exits without completing startup.
        tick.notify();post.notify();
        post.close();tick.close();
    }
    bool prepare(const Key& key){
        if(key.side!=Side::master || key.name.empty() || post.handle || tick.handle)return false;
        auto end=key.name+L"-tick";
        if(!tick.create(end.c_str()))return false;
        if(post.create(key.name.c_str()))return true;
        tick.close();return false;
    }
    static Result rendezvous(const Key& key,DWORD budget=limit_ms) {
        Event first,second;
        if(key.side!=Side::caves || key.name.empty() || !budget ||
            !first.open(key.name.c_str()) || !second.open((key.name+L"-tick").c_str()))return {"unpaired",0};
        const auto start=GetTickCount64();
        budget=(std::min)(budget,limit_ms);
        auto state=WaitForSingleObject(first.handle,budget);
        if(state!=WAIT_OBJECT_0)return {state==WAIT_TIMEOUT?"limit":"cancelled",GetTickCount64()-start};
        // Both validated DoneLoading and the first update follow DoneLoadingMap. A paused Master
        // might not tick. Allow only a small part of the remaining budget.
        const auto spent=GetTickCount64()-start;
        const DWORD tail=spent<budget?(std::min)(tick_grace_ms,budget-static_cast<DWORD>(spent)):0;
        state=WaitForSingleObject(second.handle,tail);
        return {state==WAIT_OBJECT_0?"tick":state==WAIT_TIMEOUT?"post":"cancelled",GetTickCount64()-start};
    }
};
}
