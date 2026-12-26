#pragma once
#include "lookup_path.hpp"
#include <memory>
#include <unordered_map>
#include <unordered_set>

namespace dst768513 {
struct Search {
    HANDLE h=INVALID_HANDLE_VALUE;
    ~Search(){if(h!=INVALID_HANDLE_VALUE)FindClose(h);}
};
template<class Fn>bool list_dir(const fs::path& dir,Fn add,bool verifyAliases=false){
    WIN32_FIND_DATAW f{};
    auto pattern=win_path(dir/L"*");
    Search scan;
    scan.h=FindFirstFileExW(pattern.c_str(),verifyAliases?FindExInfoStandard:FindExInfoBasic,&f,FindExSearchNameMatch,
                           nullptr,FIND_FIRST_EX_LARGE_FETCH);
    if(scan.h==INVALID_HANDLE_VALUE)return false;
    do{
        if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L".."))continue;
        // Tilde names are already filtered from input. A manually assigned
        // short name without a tilde could alias an otherwise absent request.
        if(verifyAliases&&f.cAlternateFileName[0]&&!wcschr(f.cAlternateFileName,L'~')&&
           _wcsicmp(f.cAlternateFileName,f.cFileName))return false;
        if(!add(f.cFileName,f.dwFileAttributes))return false;
    }while(FindNextFileW(scan.h,&f));
    return GetLastError()==ERROR_NO_MORE_FILES;
}
struct Change {
    HANDLE h=INVALID_HANDLE_VALUE;
    void reset(){
        if(h!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(h);
        h=INVALID_HANDLE_VALUE;
    }
    ~Change(){reset();}
    Change()=default;
    Change(const Change&)=delete;
    bool watch(const fs::path& dir,bool recurse=false,bool contents=false){
        if(h!=INVALID_HANDLE_VALUE||!path_index::ordinary_dir(dir))return false;
        h=FindFirstChangeNotificationW(win_path(dir).c_str(),recurse,FILE_NOTIFY_CHANGE_DIR_NAME|
                     FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_ATTRIBUTES|
                     (contents?(FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE):0));
        return h!=INVALID_HANDLE_VALUE;
    }
    bool clean()const{return h!=INVALID_HANDLE_VALUE&&WaitForSingleObject(h,0)==WAIT_TIMEOUT;}
    bool dirty()const{return h!=INVALID_HANDLE_VALUE&&!clean();}
};

namespace path_index {
inline std::string lower(std::string value){
    for(auto& c:value)if(c>='A'&&c<='Z')c+=32;
    return value;
}
inline bool resource(std::string_view path){
    auto slash=path.find('/');
    if(slash==path.npos)return false;
    auto sub=path.substr(0,slash);
    if(sub=="scripts")return path.ends_with(".lua")||path.ends_with(".po");
    if(sub=="anim")return path.ends_with(".zip")||path.ends_with(".dyn");
    if(sub=="sound")return path.ends_with(".fsb")||path.ends_with(".fev");
    if(sub=="fonts")return path.ends_with(".otf")||path.ends_with(".ttf");
    if(sub=="shaders")return path.ends_with(".ksh");
    if(sub=="haptics")return path.ends_with(".wav");
    if(sub=="movies")return path.ends_with(".ogv");
    if(sub=="levels"&&path.ends_with(".bin"))return true;
    return (sub=="levels"||sub=="images"||sub=="bigportraits"||sub=="minimap"||sub=="fx")&&
           (path.ends_with(".tex")||path.ends_with(".xml"));
}
// Lazy snapshots are strictly bounded across all roots. A failed or partial
// enumeration never serves a negative answer. Existing mod files must still
// pass through the original manifest and mod-path predicates.
struct Budget {
    static constexpr size_t maxPages=4096,maxNames=262144,maxBytes=16u<<20;
    size_t pages=0,names=0,bytes=0;
    bool full()const{return pages>=maxPages||names>=maxNames||bytes>=maxBytes;}
};
struct TextHash {
    using is_transparent=void;
    size_t operator()(std::string_view s)const noexcept{return std::hash<std::string_view>{}(s);}
};
template<class Value>
using TextMap=std::unordered_map<std::string,Value,TextHash,std::equal_to<>>;
struct Page {
    bool complete=false,unicode=false;
    size_t bytes=0;
    TextMap<bool> children;
    void read(const fs::path& dir,Budget& budget,bool mod,bool root=false,bool workshop=false){
        if(budget.full())return;
        ++budget.pages;
        if(!ordinary_dir(dir))return;
        complete=list_dir(dir,[&](const wchar_t* name,DWORD flags){
            if(budget.names+children.size()>=Budget::maxNames||children.size()>=32768)return false;
            if(flags&FILE_ATTRIBUTE_REPARSE_POINT)return !mod;
            const bool directory=(flags&FILE_ATTRIBUTE_DIRECTORY)!=0;
            std::wstring_view wide(name);
            auto key=utf8(wide);
            if(key.empty())return false;
            unicode=unicode||!ascii(key);
            bytes+=key.size();
            if(bytes+budget.bytes>Budget::maxBytes)return false;
            if(mod)key=lower(std::move(key));
            if(root&&!directory){
                if(key=="mod.manifest"&&workshop){
                    if(!ordinary_manifest(dir/name))return false;
                }else if(key.ends_with(".zip")||key.ends_with(".bin")||key.ends_with(".pak")||
                         key.ends_with(".manifest"))return false;
            }
            return children.emplace(std::move(key),directory).second;
        },mod);
        if(root&&complete){
            auto file=[&](const char* name){
                auto found=children.find(name);
                return found!=children.end()&&!found->second;
            };
            complete=file("modmain.lua")&&file("modinfo.lua");
        }
        if(!complete){children={};bytes=0;return;}
        budget.names+=children.size();
        budget.bytes+=bytes;
    }
};
struct Tree {
    fs::path base;
    Change notice;
    TextMap<Page> pages;
    bool ready=false;
    bool mod=false,workshop=false;
    uint64_t lastUse=0;
    void clear(Budget& budget){
        for(auto& [unused,page]:pages){
            budget.names-=page.children.size();
            budget.bytes-=page.bytes;
            --budget.pages;
        }
        pages.clear();
        notice.reset();
        ready=false;
    }
    void init(const fs::path& dir,bool isMod,bool isWorkshop){
        base=dir;
        mod=isMod;workshop=isWorkshop;
        ready=notice.watch(dir,true);
    }
    // Only loose files can supply a positive hit. Only mod lookups can
    // supply a negative hit. A missing data file may live in a bundle.
    // In snapshot-only mode never touch the file system or populate pages.
    // The caller must check all relevant watches together before using a hit.
    bool match(std::string_view relative,Budget& budget,bool snapshotOnly=false){
        if(!ready)return false;
        if(!snapshotOnly&&!notice.clean()){
            clear(budget);
            // The first lookup after a change is always handled by the game.
            // Watch the new directory before taking any new snapshots.
            ready=notice.watch(base,true);
            return false;
        }
        std::string_view parent;
        for(size_t pos=0,depth=0;depth<32;++depth){
            auto page=pages.find(parent);
            if(page==pages.end()){
                if(snapshotOnly||budget.full())return false;
                const auto path=parent.empty()?base:physical(base,parent);
                Page candidate;
                candidate.read(path,budget,mod,parent.empty()&&mod,workshop);
                page=pages.try_emplace(std::string(parent),std::move(candidate)).first;
            }
            if(!page->second.complete)return false;
            size_t slash=relative.find('/',pos);
            auto part=relative.substr(pos,slash-pos);
            auto& entries=page->second.children;
            auto item=entries.find(part);
            // Most mod paths are already lower-case. Fall back to the exact
            // Windows-safe folding policy without allocating for those keys.
            if(mod&&item==entries.end()&&std::any_of(part.begin(),part.end(),[](char c){return c>='A'&&c<='Z';}))
                item=entries.find(lower(std::string(part)));
            if(item==entries.end()){
                // Keep V2's conservative treatment of existing local asset
                // directories. Only unpacked workshop mods and Lua scripts
                // permit a file-level negative result.
                if(!mod||(slash==relative.npos&&!workshop&&!relative.starts_with("scripts/")))return false;
                // ASCII folding alone is insufficient for Windows Unicode
                // case aliases. Verify ambiguous misses with the filesystem.
                if(page->second.unicode||!ascii(relative))
                    return !snapshotOnly&&absent_file(physical(base,relative));
                return true;
            }
            if(slash==relative.npos)return !mod&&!item->second;
            if(!item->second)return false;
            parent=relative.substr(0,slash);
            pos=slash+1;
        }
        return false;
    }
};
} // namespace path_index

using LocalRoot=path_index::Tree;
struct Lookup {
    static constexpr size_t maxRoots=512;
    fs::path mods,workshop;
    path_index::TextMap<std::unique_ptr<LocalRoot>> roots;
    path_index::Tree loose;
    // Data-only junctions are common in split installs and in offline labs.
    // A linked directory can prove only that an exact resource is present.
    // Script roots and all mod/Workshop paths retain their original rules.
    std::unordered_map<std::string,std::unique_ptr<LocalRoot>> linked;
    size_t linkedHits=0;
    path_index::Budget budget;
    Change gameNotice,modNotice,workshopNotice,workshopParent,legacyNotice;
    std::unordered_set<std::string,path_index::TextHash,std::equal_to<>> legacy;
    bool enabled=false,checkLong=false,noLong=false,legacyWatched=false;
    size_t negative=0,positive=0,workshopNegative=0,longChecks=0,longMismatch=0;
    uint64_t sequence=0,evictions=0,rebuilds=0,snapPositive=0,snapNegative=0;
    void (*pathIssue)(const wchar_t*,const wchar_t*,DWORD)=nullptr;

    bool init_workshop(const fs::path& data){
        auto dir=path_index::workshop_dir(data);
        if(dir.empty()||!workshopParent.watch(dir.parent_path())||!workshopNotice.watch(dir))return false;
        auto cached=data.parent_path()/L"cached_mods";
        if(!path_index::absent_file(cached)){
            if(!legacyNotice.watch(cached))return false;
            legacyWatched=true;
            if(!list_dir(cached,[&](const wchar_t* name,DWORD){
                std::wstring_view s(name);
                auto digits=s.substr(0,s.find_first_not_of(L"0123456789"));
                if(!digits.empty())legacy.emplace(digits.begin(),digits.end());
                return legacy.size()<4096;
            }))return false;
        }
        workshop=std::move(dir);
        return true;
    }
    void init(fs::path data)try{
        enabled=false;
        roots.clear();linked.clear();loose.clear(budget);budget={};
        gameNotice.reset();modNotice.reset();legacyNotice.reset();
        workshopNotice.reset();workshopParent.reset();
        workshop.clear();legacy.clear();legacyWatched=false;
        if(!setting("LOADPROF_EXISTS_INDEX",1)||!data.is_absolute())return;
        data=data.lexically_normal().make_preferred();
        if(data.root_name().native().size()!=2||GetDriveTypeW(data.root_path().c_str())!=DRIVE_FIXED)return;
        for(auto p=data;p.has_relative_path();p=p.parent_path())if(!path_index::ordinary_dir(p))return;
        enabled=true;
        noLong=setting("LOADPROF_NO_LONG_PATH",0)!=0;
        checkLong=!noLong&&setting("LOADPROF_CHECK_LONG_PATH",0);
        mods=data.parent_path()/L"mods";
        if(!gameNotice.watch(data.parent_path()))return;
        loose.init(data,false,false);
        if(modNotice.watch(mods))init_workshop(data);
    }catch(...){enabled=false;}

    // Called by the Lua owner thread. Changes to an individual mod only
    // invalidate that tree. A parent rename or a new local override can
    // change which physical tree is authoritative, so rediscover all roots.
    bool refresh(bool mod){
        if(!enabled||gameNotice.h==INVALID_HANDLE_VALUE)return false;
        HANDLE notices[]={gameNotice.h,modNotice.h,workshopNotice.h,workshopParent.h,legacyNotice.h};
        DWORD count=1;
        if(mod&&modNotice.h!=INVALID_HANDLE_VALUE){
            count=2;
            if(!workshop.empty())count=legacyWatched?5:4;
        }
        if(WaitForMultipleObjects(count,notices,FALSE,0)!=WAIT_TIMEOUT){
            ++rebuilds;
            init(loose.base);
            return false;
        }
        return true;
    }
    void make_room(){
        while(!roots.empty()&&(roots.size()>=maxRoots||budget.full())){
            auto oldest=std::min_element(roots.begin(),roots.end(),[](const auto& a,const auto& b){
                return a.second->lastUse<b.second->lastUse;
            });
            oldest->second->clear(budget);
            roots.erase(oldest);++evictions;
        }
    }

    bool clean(const path_index::Tree& tree)const{
        HANDLE watches[]={tree.notice.h,gameNotice.h,modNotice.h,workshopNotice.h,
                          workshopParent.h,legacyNotice.h};
        DWORD count=tree.workshop?(legacyWatched?6u:5u):(tree.mod?3u:2u);
        return WaitForMultipleObjects(count,watches,FALSE,0)==WAIT_TIMEOUT;
    }
    // Verify indexed physical results when requested. Keep Win32 error
    // codes and aliases intact by falling back to the original Klei call.
    bool checked(const path_index::Tree& tree,std::string_view key){
        if(!clean(tree))return false;
        if(!checkLong)return !noLong||tree.base.native().size()+1+key.size()<248;
        const auto file=win_path(path_index::physical(tree.base,key));
        ++longChecks;
        std::vector<wchar_t> result(file.native().size()+1);
        DWORD count=GetLongPathNameW(file.c_str(),result.data(),static_cast<DWORD>(result.size()));
        DWORD error=count?ERROR_SUCCESS:GetLastError();
        if(count>=result.size()&&count<32768){
            result.resize(count);
            count=GetLongPathNameW(file.c_str(),result.data(),static_cast<DWORD>(result.size()));
            error=count?ERROR_SUCCESS:GetLastError();
        }
        if(tree.mod&&!count&&(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND))return true;
        if(!tree.mod&&count&&count<result.size()&&file.native()==result.data())return true;
        ++longMismatch;
        if(pathIssue)pathIssue(file.c_str(),count&&count<result.size()?result.data():L"",error);
        return false;
    }
    bool linked_present(std::string_view key){
        using namespace path_index;
        auto slash=key.find('/');
        if(slash==key.npos||key.starts_with("scripts/")||!ascii(key)||!loose.notice.clean())return false;
        std::string root(key.substr(0,slash));
        LocalRoot* linkedRoot=nullptr;
        if(auto found=linked.find(root);found!=linked.end()){
            linkedRoot=found->second.get();
        }else{
            // Do not accumulate null entries for arbitrary misses or let
            // a transient handle/notification failure suppress retries.
            if(linked.size()>=maxRoots||!setting("DSTFAST_LINKED_ASSETS",1))return false;
            const auto folder=loose.base/root;
            const auto attrs=GetFileAttributesW(win_path(folder).c_str());
            if(attrs==INVALID_FILE_ATTRIBUTES||!(attrs&FILE_ATTRIBUTE_DIRECTORY)||
               (attrs&FILE_ATTRIBUTE_OFFLINE))return false;
            if(!(attrs&FILE_ATTRIBUTE_REPARSE_POINT)){
                // The data tree notification invalidates ordinary directories.
                if(loose.notice.clean())linked.try_emplace(root,nullptr);
                return false;
            }
            // Only local volume junctions with the identical data/<kind>
            // suffix. No file links, UNC names or links inside the target.
            WIN32_FIND_DATAW info{};
            Search scan;
            scan.h=FindFirstFileW(win_path(folder).c_str(),&info);
            if(scan.h==INVALID_HANDLE_VALUE||info.dwReserved0!=IO_REPARSE_TAG_MOUNT_POINT)return false;
            FileHandle h(CreateFileW(win_path(folder).c_str(),FILE_READ_ATTRIBUTES,
                FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS,nullptr));
            if(h.h==INVALID_HANDLE_VALUE)return false;
            DWORD n=GetFinalPathNameByHandleW(h.h,nullptr,0,0);
            if(!n||n>32767)return false;
            std::wstring physicalName(n,L'\0');
            if(GetFinalPathNameByHandleW(h.h,physicalName.data(),n,0)!=n-1)return false;
            physicalName.resize(n-1);
            if(!physicalName.starts_with(L"\\\\?\\"))return false;
            const fs::path dest(physicalName.substr(4));
            if(!dest.is_absolute()||dest.root_name()!=loose.base.root_name()||
               dest.filename()!=folder.filename()||dest.parent_path().filename()!=L"data")return false;
            for(auto d=dest;d.has_relative_path();d=d.parent_path())if(!ordinary_dir(d))return false;
            auto tree=std::make_unique<LocalRoot>();tree->init(dest,false,false);
            if(!tree->ready||!loose.notice.clean())return false;
            linkedRoot=linked.try_emplace(root,std::move(tree)).first->second.get();
        }
        if(!linkedRoot||!linkedRoot->match(key.substr(slash+1),budget)||
           !linkedRoot->notice.clean())return false;
        // Check the original spelling too. A renamed junction cannot turn an
        // old positive into a false answer even just before notification.
        auto file=win_path(physical(loose.base,key));
        auto a=GetFileAttributesW(file.c_str());
        if(a==INVALID_FILE_ATTRIBUTES||a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)||
           !checked(loose,key))return false;
        ++linkedHits;
        return true;
    }
    bool present_key(std::string_view key){
        if(!enabled||!path_index::resource(key))return false;
        if(!checkLong&&!noLong&&path_index::ascii(key)&&loose.match(key,budget,true)&&clean(loose)){
            ++snapPositive;++positive;return true;
        }
        if(!refresh(false))return false;
        if(loose.notice.dirty()){
            for(auto& [_,tree]:linked)if(tree)tree->clear(budget);
            linked.clear();
            loose.clear(budget);
            loose.ready=loose.notice.watch(loose.base,true);
            return false;
        }
        if(!loose.match(key,budget)){
            if(!linked_present(key))return false;
        }else if(!path_index::unambiguous(loose.base,key)||!checked(loose,key))return false;
        ++positive;return true;
    }
    bool present(std::string_view raw){
        std::string storage;
        return present_key(path_index::asset_key(raw,storage));
    }
    bool missing(std::string_view name,std::string_view manifest,std::string_view relative={}){
        if(!enabled||modNotice.h==INVALID_HANDLE_VALUE)return false;
        std::string storage;
        auto key=path_index::mod_key(name,storage);
        auto slash=key.find('/');
        if(slash==key.npos||!slash)return false;
        // The Lua argument (or storage above) remains live for this call.
        // Store an owning copy only on a new root. No borrowed key escapes.
        const auto folder=key.substr(0,slash);
        if(std::any_of(folder.begin(),folder.end(),[](unsigned char c){
               return c<128&&!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
                              c=='_'||c=='-'||c==' '||c=='.');
           })||
           (!manifest.empty()&&manifest!=folder))return false;
        const auto file=std::string_view(key).substr(slash+1);
        if(!path_index::resource(file)||(!relative.empty()&&relative!=file&&data_key(relative)!=file))return false;
        const bool ugc=folder.size()>=9&&!_strnicmp(folder.data(),"workshop-",9);
        auto id=ugc?folder.substr(9):std::string_view{};
        if(ugc&&(!folder.starts_with("workshop-")||!path_index::valid_id(id)||workshop.empty()||
                 legacy.contains(id)))return false;
        auto i=roots.find(folder);
        // Same validation as the slow path. Never cache a final answer or a
        // user path; an existing snapshot only cuts duplicate kernel waits.
        if(i!=roots.end()&&!checkLong&&!noLong&&path_index::ascii(key)){
            auto& root=*i->second;
            if(root.match(file,budget,true)&&clean(root)){
                root.lastUse=++sequence;++snapNegative;
                if(ugc)++workshopNegative;else ++negative;
                return true;
            }
        }
        // A rebuild invalidates i. refresh always returns false in that case.
        if(!refresh(true))return false;
        if(i==roots.end()){
            make_room();
            if(budget.full()||!modNotice.clean()||!gameNotice.clean()||
               (ugc&&(!workshopNotice.clean()||!workshopParent.clean()||
               (legacyWatched&&!legacyNotice.clean()))))return false;
            auto root=std::make_unique<LocalRoot>();
            std::string keyCopy(folder);
            if(!ugc)root->init(path_index::physical(mods,folder),true,false);
            else if(path_index::absent_file(mods/keyCopy)&&path_index::absent_file(mods/(keyCopy+".zip"))&&
                    path_index::absent_file(mods/(keyCopy+".bin")))root->init(workshop/id,true,true);
            i=roots.emplace(std::move(keyCopy),std::move(root)).first;
        }
        auto& root=*i->second;
        root.lastUse=++sequence;
        if(!path_index::unambiguous(ugc?workshop:mods,ugc?std::string_view(key).substr(9):std::string_view(key)))return false;
        if(!root.match(file,budget)||!checked(root,file))return false;
        if(ugc)++workshopNegative;
        else ++negative;
        return true;
    }
};
}
