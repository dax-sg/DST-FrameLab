#pragma once
#include "lookup.hpp"
#include <atomic>
#include <mutex>
#include <shared_mutex>

namespace dst768513 {
namespace long_names {
// Only the game EXE's import is redirected. The plugin's own Win32 import
// stays available for misses, buffer probes, failures and diagnostic checks.
struct Root {
    fs::path path;
    Change changes;
    bool init(const fs::path& dir){
        if(dir.empty())return false;
        path=dir;
        return changes.watch(path,true);
    }
    bool under(const fs::path& full)const{
        const auto& s=full.native();
        const auto& prefix=path.native();
        return !prefix.empty()&&s.size()>prefix.size()+1&&s[prefix.size()]==L'\\'&&
               s.compare(0,prefix.size(),prefix)==0;
    }
    // No short names, device names, traversal, junctions, or ambiguous case
    // folding in indexed file components. Reject anything we cannot observe.
    bool ordinary(const fs::path& full)const{
        if(!under(full))return false;
        auto rest=full.native().substr(path.native().size()+1);
        auto s=path_index::utf8(rest);
        if(s.empty())return false;
        std::replace(s.begin(),s.end(),'\\','/');
        if(data_key(s)!=s)return false;
        auto current=full;
        for(unsigned i=0;i<64&&current!=path;++i){
            DWORD flags=GetFileAttributesW(win_path(current).c_str());
            if(flags==INVALID_FILE_ATTRIBUTES||(flags&FILE_ATTRIBUTE_REPARSE_POINT))return false;
            current=current.parent_path();
        }
        return current==path;
    }
};
struct State {
    Root data,mods,workshop;
    Change game,content;
    bool check=false;
    std::shared_mutex lock;
    std::unordered_map<std::string,Root*> entries;
    std::atomic<unsigned long long> hits{},checks{},mismatches{},repairs{},rebuilds{},relativeHits{};
    uint64_t generation=0;
    Root* select(const fs::path& full){
        if(data.under(full))return &data;
        if(mods.under(full))return &mods;
        if(workshop.under(full)){
            auto name=full.native().substr(workshop.path.native().size()+1);
            auto sep=name.find(L'\\');
            if(sep!=name.npos&&path_index::valid_id(path_index::utf8(name.substr(0,sep))))return &workshop;
        }
        return nullptr;
    }
    bool clean(Root* root)const{
        if(!root)return false;
        HANDLE watches[]={root->changes.h,root==&workshop?content.h:game.h};
        return WaitForMultipleObjects(2,watches,FALSE,0)==WAIT_TIMEOUT;
    }
    // Locked by the caller. Never reuse results from a previous directory
    // generation after the observer has been replaced.
    void renew(Root& root){
        if(root.path.empty())return;
        ++generation;
        ++rebuilds;
        std::erase_if(entries,[&](auto& item){return item.second==&root;});
        root.changes.reset();
        for(auto p=root.path;p.has_relative_path();p=p.parent_path())if(!path_index::ordinary_dir(p))return;
        root.changes.watch(root.path,true);
    }
    void refresh(){
        if(game.dirty()){
            game.reset();
            game.watch(data.path.parent_path());
            renew(data);renew(mods);
        }else{
            if(data.changes.dirty())renew(data);
            if(mods.changes.dirty())renew(mods);
        }
        if(content.dirty()){
            content.reset();
            content.watch(workshop.path.parent_path());
            renew(workshop);
        }else if(workshop.changes.dirty())renew(workshop);
    }
};
inline std::atomic<std::shared_ptr<State>> state;
inline fs::path decode(const std::string& input){
    auto s=path_index::wide(input,CP_ACP);
    if(s.empty())return {};
    if(!path_index::ascii(input)){
        std::string back(input.size(),'\0');
        if(!WideCharToMultiByte(CP_ACP,0,s.data(),static_cast<int>(s.size()),back.data(),
                                static_cast<int>(back.size()),nullptr,nullptr)||back!=input)return {};
    }
    return fs::path(s);
}
inline fs::path resolve(const std::string& raw){
    auto name=decode(raw);
    if(name.empty()||name.native().starts_with(L"\\\\")||
       (name.has_root_name()&&!name.is_absolute()))return {};
    auto key=path_index::utf8(name.relative_path().native());
    if(data_key(key).empty()&&(name.is_absolute()||path_index::normalize(key,true).empty()))return {};
    wchar_t full[1024]{};
    auto n=GetFullPathNameW(name.c_str(),1024,full,nullptr);
    if(!n||n>=1024)return {};
    return fs::path(full);
}
// A failed legacy MAX_PATH lookup can be repaired without guessing an
// expanded short name only if the extended wide query returns the exact
// same full path. Preserve the caller's original separators and relativity.
inline bool repair(State& c,const std::string& raw){
    auto name=decode(raw);
    if(name.empty()||name.native().starts_with(L"\\\\")||
       (name.has_root_name()&&!name.is_absolute()))return false;
    DWORD required=GetFullPathNameW(name.c_str(),0,nullptr,nullptr);
    if(required<=MAX_PATH||required>32768)return false;
    std::wstring buf(required,L'\0');
    DWORD n=GetFullPathNameW(name.c_str(),static_cast<DWORD>(buf.size()),buf.data(),nullptr);
    if(n<MAX_PATH||n>=buf.size())return false;
    buf.resize(n);
    fs::path full(buf);
    Root* root=c.select(full);
    if(!root)return false;
    uint64_t generation;
    {
        std::lock_guard guard(c.lock);
        c.refresh();
        generation=c.generation;
        if(!c.clean(root))return false;
    }
    if(!root->ordinary(full))return false;
    auto extended=win_path(full);
    std::wstring actual(extended.native().size()+1,L'\0');
    DWORD got=GetLongPathNameW(extended.c_str(),actual.data(),static_cast<DWORD>(actual.size()));
    if(!got||got!=extended.native().size()||extended.native()!=actual.c_str())return false;
    if(!name.is_absolute()){
        std::wstring again(n+1,L'\0');
        if(GetFullPathNameW(name.c_str(),n+1,again.data(),nullptr)!=n||buf!=again.c_str())return false;
    }
    std::lock_guard guard(c.lock);
    return c.generation==generation&&c.clean(root);
}
} // namespace long_names

inline bool prepare_long_names(const fs::path& data)noexcept try{
    using namespace long_names;
    state.store(nullptr);
    if(setting("LOADPROF_NO_LONG_PATH",0)||!data.is_absolute())return false;
    auto dir=data.lexically_normal().make_preferred();
    if(dir.root_name().native().size()!=2||GetDriveTypeW(dir.root_path().c_str())!=DRIVE_FIXED||
       _wcsicmp(dir.filename().c_str(),L"data"))return false;
    for(auto p=dir;p.has_relative_path();p=p.parent_path())if(!path_index::ordinary_dir(p))return false;
    auto c=std::make_shared<State>();
    if(!c->game.watch(dir.parent_path())||!c->data.init(dir))return false;
    c->mods.init(dir.parent_path()/L"mods");
    auto workshop=path_index::workshop_dir(dir);
    if(!workshop.empty()&&c->content.watch(workshop.parent_path()))c->workshop.init(workshop);
    c->check=setting("LOADPROF_CHECK_LONG_PATH",0)!=0;
    state.store(c);
    return true;
}catch(...){return false;}

inline DWORD WINAPI game_long_name(LPCSTR input,LPSTR output,DWORD capacity)noexcept{
    const DWORD before=GetLastError();
    struct LastError {
        DWORD value;
        ~LastError(){SetLastError(value);}
    } last{before};
    auto native=[&](){
        SetLastError(before);
        DWORD result=GetLongPathNameA(input,output,capacity);
        last.value=GetLastError();
        return result;
    };
    try{
        auto c=long_names::state.load();
        if(!c||!input||(!output&&capacity)||!AreFileApisANSI())return native();
        size_t length=strnlen(input,32768);
        if(!length||length>=32768)return native();
        std::string raw(input,length);
        bool absolute=length>3&&raw[1]==':'&&raw[2]=='\\'&&raw.find('/')==raw.npos;
        bool eligible=length<MAX_PATH&&capacity>length&&output;
        std::string scoped;
        fs::path resolved;
        if(eligible&&!absolute){
            resolved=long_names::resolve(raw);
            if(resolved.empty()||!c->select(resolved))eligible=false;
            else{
                scoped=raw;
                scoped.push_back('\0');
                scoped+=path_index::utf8(resolved.native());
            }
        }
        const auto& key=absolute?raw:scoped;
        uint64_t generation=0;
        bool cached=false;
        if(eligible){
            // Read hits may overlap other readers. Only rebuild/insertion
            // requires exclusive access. Native fallback runs with no lock.
            std::shared_lock lock(c->lock);
            auto i=c->entries.find(key);
            cached=i!=c->entries.end()&&c->clean(i->second);
            if(!cached){
                lock.unlock();
                std::lock_guard writer(c->lock);
                c->refresh();generation=c->generation;
            }else generation=c->generation;
            if(cached&&!absolute&&long_names::resolve(raw)!=resolved){
                lock.unlock();return native();
            }
            if(cached&&!c->check){
                std::memmove(output,raw.c_str(),length+1);
                ++c->hits;
                if(!absolute)++c->relativeHits;
            }
        }
        if(cached&&!c->check)return static_cast<DWORD>(length);
        DWORD result=native();
        DWORD error=last.value;
        try{
            bool exact=output&&result==length&&result<capacity&&!std::memcmp(output,raw.c_str(),length+1);
            if(cached){
                ++c->checks;
                if(!exact){
                    ++c->mismatches;
                    std::lock_guard lock(c->lock);
                    c->entries.erase(key);
                }
            }else if(exact&&eligible){
                auto full=absolute?long_names::decode(raw):long_names::resolve(raw);
                auto root=c->select(full);
                if(root&&(absolute||full==resolved)&&root->ordinary(full)){
                    std::lock_guard lock(c->lock);
                    if(c->generation==generation&&c->entries.size()<8192&&c->clean(root))c->entries.try_emplace(key,root);
                }
            }else if(!result&&!c->check&&(error==ERROR_FILENAME_EXCED_RANGE||
                  error==ERROR_PATH_NOT_FOUND||error==ERROR_FILE_NOT_FOUND)&&
                  (length>=MAX_PATH||!absolute)&&long_names::repair(*c,raw)){
                result=static_cast<DWORD>(length+1);
                if(output&&capacity>length){
                    std::memmove(output,raw.c_str(),length+1);
                    --result;
                }
                ++c->repairs;
                error=before;
            }
        }catch(...){}
        last.value=error;
        return result;
    }catch(...){return native();}
}
}
