#include "work_budget.hpp"
// Active game cache for the exact scripts.zip bound at client startup.
#include "bridge.hpp"
#include "client768513.hpp"
#include "load768513.inc"
#include "stream.hpp"
#include "lookup.hpp"
#include "catalog.hpp"
#include "early.hpp"
#include "diagnostics.hpp"
#include "native_paths.hpp"
#include "chunks.hpp"
#include "profiler.hpp"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <charconv>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

int dst_prefetch_scripts(ZipCache*);
int dst_attach_features(lua_State*,const Lua51*,const LoadAPI*,int*,bool);
std::string dst_archive_digest(ZipCache*);
const char* dst_source_view(ZipCache*,const char*,size_t&,const char*&,unsigned,unsigned&);
size_t dst_fast_inflated(const ZipCache*);
namespace dst768513 {
namespace fs=std::filesystem;
namespace {

struct Pack {
    Lookup lookup;
    ZipCache* scripts=nullptr;
    Lua51 lua{};
    Log log=nullptr;
    unsigned vm=0;
    bool pending=false,initialized=false;
    size_t repeats=0,rebound=0,distinct=0,servedBytes=0;
    size_t deferredRequests=0,scriptViews=0,vanillaMiss=0,aliasMiss=0,animMiss=0,scriptMiss=0;
    std::string archive;
    fs::path loadedData;
    void (*pushlstring)(lua_State*,const char*,size_t)=nullptr;
    std::vector<ZipCache*> indexes;
    size_t files=0,poHits=0,poSaves=0,exists=0,fallback=0,errors=0;
    ~Pack(){for(auto a:indexes)dst_zip_close(a);}
};
Pack store;
using Timer=std::chrono::steady_clock;
uint64_t script_us=0,discrepancies=0,localChunks=0;
bool traceRequests=false;
uint64_t calls[4]{},elapsed[4]{};
Timer::time_point stamps[4];
int clock_tag(lua_State* L){
    size_t len=0;
    auto key=store.lua.tolstring(L,1,&len);
    if(key&&len==1&&store.log){
        if(*key=='U')store.log("Lua memory roundtrip: API unavailable, using source");
        if(*key=='R')store.log("Lua memory roundtrip: disabled by VM policy or failed self-test, using source");
        if(*key=='Y')store.log("Lua memory roundtrip: supported in this VM");
        if(*key=='H')++localChunks;
    }
    if(key&&len==1&&*key=='!')++discrepancies;
    if(key&&len==1&&*key>='a'&&*key<='h'){
        const int group=(*key-'a')/2;
        if((*key-'a')%2==0){
            stamps[group]=Timer::now();
        }
        else {
            ++calls[group];
            elapsed[group]+=std::chrono::duration_cast<std::chrono::nanoseconds>(Timer::now()-stamps[group]).count();
        }
    }
    return 0;
}
void summary(){
    auto& c=store;if(!c.log)return;
    ZipStats z{};dst_zip_stats(c.scripts,&z);
    if(traceRequests)c.log("timers parse=%.1f ms vanilla_scripts=%llu/%.1f ms vanilla_exists=%llu/%.1f ms mod_scripts=%llu/%.1f ms mod_exists=%llu/%.1f ms",script_us/1000.,calls[0],elapsed[0]/1e6,calls[1],elapsed[1]/1e6,calls[2],elapsed[2]/1e6,calls[3],elapsed[3]/1e6);
    auto mem=ram::stats();
    c.log("store connected=%d local=%llu shared=%llu saved=%llu rejected=%llu published=%llu bytes=%llu",
          int(mem.connected),mem.local,mem.shared,mem.saved,mem.rejected,mem.published,mem.bytes);
    c.log("paths workshop_missing=%zu long_checks=%zu long_fallback=%zu",c.lookup.workshopNegative,c.lookup.longChecks,c.lookup.longMismatch);
    c.log("paths loose_hits=%zu missing_local=%zu disagreements=%llu local_chunks=%llu",c.lookup.positive,c.lookup.negative,discrepancies,localChunks);
    c.log("cache vm=%u zip_hits=%llu scripts=%zu PO_hits=%zu PO_new=%zu indexed=%zu fallback=%zu errors=%zu",
          c.vm,static_cast<unsigned long long>(z.hits),c.files,c.poHits,c.poSaves,c.exists,c.fallback,c.errors);
}
bool finish_pack(Pack& c){
    if(!c.pending)return c.scripts!=nullptr;
    auto zip=early::acquire(c.loadedData,c.archive,c.log,&c.pending,0);
    if(zip){c.indexes.push_back(zip);c.scripts=zip;}
    else if(c.pending)++c.deferredRequests;
    return zip!=nullptr;
}
int phase(lua_State*)try{stream_report("assets");catalog::report("assets");return 0;}catch(...){return 0;}
// A single VM-private callback. Never return file bytes or compiled code
// from paths outside the registered mod set. Only normal text is eligible.
int mod_access(lua_State* L)try{
    auto& c=store;auto& a=c.lua;
    const int top=a.gettop(L);
    auto arg=[&](int i)->std::string_view{
        if(i>top)return {};
        size_t n{};auto p=a.tolstring(L,i,&n);
        return p&&n<=128*1024?std::string_view(p,n):std::string_view{};
    };
    auto ret=[&](std::string_view s){
        if(s.empty())return 0;
        c.pushlstring(L,s.data(),s.size());return 1;
    };
    const auto cmd=arg(1);
    if(cmd=="sync"){
        if(!catalog::select(arg(2),arg(3))){catalog::retire();return 0;}
        return ret("1");
    }
    if(cmd=="index")return ret(setting("LOADPROF_EXISTS_INDEX",1)?"1":"0");
    if(cmd=="observe"){catalog::observe(arg(2));return 0;}
    if(cmd=="check")return ret(catalog::qualify(arg(2),arg(3),arg(4)));
    if(cmd=="stats"){
        const auto mem=ram::stats();
        return ret(catalog::counters()+early::counters()+diagnostics::current()+work::counters()+
            " unique_sources="+std::to_string(c.distinct)+" cross_vm_reads="+std::to_string(c.rebound)+
            " same_vm_reads="+std::to_string(c.repeats)+" source_bytes="+std::to_string(c.servedBytes)+
            " fast_inflate="+std::to_string(dst_fast_inflated(c.scripts))+
            " linked_hits="+std::to_string(c.lookup.linkedHits)+" path_hits="+std::to_string(c.exists)+
            " path_miss="+std::to_string(c.vanillaMiss)+" anim_miss="+std::to_string(c.animMiss)+
            " script_miss="+std::to_string(c.scriptMiss)+" unknown_paths="+std::to_string(c.aliasMiss)+
            " deferred_calls="+std::to_string(c.deferredRequests)+" source_views="+std::to_string(c.scriptViews)+
            " vm="+std::to_string(c.vm)+" vanilla_scripts="+std::to_string(c.files)+
            " po_hits="+std::to_string(c.poHits)+" po_saved="+std::to_string(c.poSaves)+
            " zip_missing="+std::to_string(c.fallback)+" parse_error="+std::to_string(c.errors)+
            " path_mismatch="+std::to_string(discrepancies)+" bytecode_hits="+std::to_string(localChunks)+
            " cache_bytes="+std::to_string(mem.bytes)+" refused_shared="+std::to_string(mem.rejected));
    }
    if(cmd=="next")return ret(catalog::next());
    if(cmd=="idle")return ret(catalog::idle()?"1":"0");
    if(cmd=="report"){catalog::report("manual");summary();return 0;}
    if(cmd=="mark"){auto s=arg(2);if(s.size()==1)catalog::mark(s.front());return 0;}
    if(cmd=="token"||cmd=="compile"||cmd=="prepare"){
        auto name=arg(2);
        if(!name.ends_with(".lua"))return 0;
        auto file=catalog::source(name,false);
        if(!file.text||file.text->empty()||file.text->size()>16u*1024*1024)return 0;
        if(cmd=="token"){
            c.pushlstring(L,file.token.data(),file.token.size());
            a.pushstring(L,file.archive?"packed":"plain");
            const auto length=std::to_string(file.text->size());
            a.pushstring(L,length.c_str());
            return 3;
        }
        if(file.archive||!setting("DSTFAST_MOD_COMPILE",1)||arg(3)!=file.token)return 0;
        if(cmd=="prepare"){
            auto limit=arg(4);
            if(limit.empty()||limit.size()>6)return 0;
            size_t cap=0;
            auto res=std::from_chars(limit.data(),limit.data()+limit.size(),cap);
            if(res.ec!=std::errc()||res.ptr!=limit.data()+limit.size()||
               cap>262144||file.text->size()>cap)return 0;
        }
        const std::string label="@"+std::string(name);
        const auto& text=*file.text;
        const size_t bom=text.starts_with("\xef\xbb\xbf")?3:0;
        if(a.loadbuffer(L,text.data()+bom,text.size()-bom,label.c_str())){
            a.settop(L,top);catalog::mark('F');return 0;
        }
        if(cmd=="prepare"){
            const auto length=std::to_string(text.size());
            a.pushstring(L,length.c_str());return 2;
        }
        return 1;
    }
    return 0;
}catch(...){return 0;}
int stats(lua_State*){summary();return 0;}
std::string filename(lua_State* L) {
    size_t n=0;
    const char* p=store.lua.tolstring(L,1,&n);
    if(!p||!n||n>4095||std::memchr(p,0,n))return {};
    return data_key({p,n});
}
bool has(ZipCache* zip,const char* key,size_t& length){
    return zip&&dst_zip_read(zip,key,nullptr,0,&length)==TOO_SMALL;
}
int absent(lua_State* L) try{
    size_t n=0,m=0;
    auto path=store.lua.tolstring(L,1,&n);
    auto manifest=store.lua.tolstring(L,2,&m);
    size_t r=0;
    auto relative=store.lua.tolstring(L,3,&r);
    if(!path||!manifest||!relative||!store.lookup.missing({path,n},{manifest,m},{relative,r}))return 0;
    store.lua.pushstring(L,"1");return 1;
}catch(...){return 0;}
int exists(lua_State* L) try{
    profile::poll();
    if(!store.lookup.enabled)return 0;
    if(store.pending)finish_pack(store);
    auto path=filename(L);
    if(path.empty()){++store.aliasMiss;return 0;}
    size_t n=0;
    // Built-in archives are already indexed and held read-only. Avoid path
    // enumeration for those positives. Long-path verification still runs.
    auto yes=[&](){++store.exists;store.lua.pushstring(L,"1");return 1;};
    if(!store.lookup.checkLong&&known_animation(path))return yes();
    if(store.lookup.checkLong&&store.lookup.present_key(path))return yes();
    for(auto z:store.indexes)if(has(z,path.c_str(),n))return yes();
    if(!store.lookup.checkLong&&store.lookup.present_key(path))return yes();
    ++store.vanillaMiss;
    if(path.starts_with("anim/"))++store.animMiss;
    if(path.starts_with("scripts/"))++store.scriptMiss;
    return 0;
}catch(...){return 0;}
int read_chunk(lua_State* L){
    return store.archive.empty()?0:chunk_access(L,store.lua,store.pushlstring,false,store.archive);
}
int write_chunk(lua_State* L){
    return store.archive.empty()?0:chunk_access(L,store.lua,store.pushlstring,true,store.archive);
}
int get_chunk(lua_State* L) {
    profile::poll();
    auto& c=store;auto& a=c.lua;int base=a.gettop(L);
    try{
        size_t n=0;
        const auto raw=a.tolstring(L,1,&n);
        if(!raw||!n||n>4095||std::memchr(raw,0,n))return 0;
        // The common scripts/*.lua form is already interned by Lua. Only
        // exact normalized entries received a label when the ZIP was opened.
        std::string_view path(raw,n);
        std::string normalized;
        if(!path.starts_with("scripts/")||path.find('\\')!=path.npos||path.find("/./")!=path.npos){
            normalized=data_key(path);path=normalized;
        }
        if(!path.starts_with("scripts/")||!path.ends_with(".lua")||
           path=="scripts/main.lua"||path=="scripts/worldgen_main.lua")return 0;
        if(c.pending&&!finish_pack(c))return 0;
        const char* label=nullptr;
        size_t size=0;unsigned previous=0;
        auto text=dst_source_view(c.scripts,path.data(),size,label,c.vm,previous);
        if(!text){++c.fallback;return 0;}
        ++c.scriptViews;c.servedBytes+=size;
        if(!previous)++c.distinct;
        else if(previous==c.vm)++c.repeats;
        else ++c.rebound;
        const auto before=traceRequests?Timer::now():Timer::time_point{};
        if(a.loadbuffer(L,text,size,label)){
            a.settop(L,base);++c.errors;return 0;
        }
        if(traceRequests)script_us+=std::chrono::duration_cast<std::chrono::microseconds>(Timer::now()-before).count();
        ++c.files;
        if(c.files==1 || c.files%1000==0)summary();
        return 1;
    }catch(...){a.settop(L,base);++c.errors;return 0;}
}
// A cache key includes the actual language source. A loose mod's PO must
// remain unchanged from just before parsing to publication. Never evaluate PO.
std::string po_key(lua_State* L) {
    size_t n=0;
    auto arg=store.lua.tolstring(L,1,&n);
    if(!arg||!n||n>4095||store.archive.empty())return {};
    std::string_view raw(arg,n);
    std::string path=data_key(raw),identity;
    if(path.starts_with("scripts/languages/") && path.ends_with(".po")){
        if(!has(store.scripts,path.c_str(),n))return {};
        identity=store.archive;
    }else{
        auto key=path_index::normalize(raw,true);
        auto slash=key.find('/');
        if(slash==key.npos||!key.ends_with(".po")||slash>96)return {};
        auto folder=key.substr(0,slash);
        auto source=catalog::source(raw,true);
        if(source.text){
            identity=store.archive+(source.archive?"packed":"plain")+source.digest;
            path="../mods/"+key;
        }else{
        if(folder.starts_with("workshop-")||folder.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=folder.npos)return {};
        // Limit local PO lookup to ordinary unpacked mods. Reject redirected
        // or ambiguous paths. The game still handles all other resources.
        auto root=store.loadedData.parent_path()/L"mods";
        auto file=root/fs::path(reinterpret_cast<const char8_t*>(key.c_str()));
        for(auto d=file.parent_path();;d=d.parent_path()){
            if(!path_index::ordinary_dir(d))return {};
            if(d==root)break;
            if(!d.has_relative_path())return {};
        }
        if(!fs::is_regular_file(root/folder/L"modinfo.lua")||
           !fs::is_regular_file(root/folder/L"modmain.lua")||
           !fs::equivalent(fs::current_path(),store.loadedData))return {};
        std::string text;
        dstfiles::ReadFileLock lock;
        if(!lock.read(file,16u<<20,text))return {};
        auto digest=ram::digest(text);
        if(digest.empty())return {};
        identity=store.archive+digest;
        path="../mods/"+key;
        }
    }
    for(int i=2;i<=3;++i){
        auto val=store.lua.tolstring(L,i,&n);if(!val||n>4095||std::memchr(val,0,n))return {};
        path+='\0';path.append(val,n);
    }
    return ram::key(ram::Type::translation,{identity,path});
}
int po_store(lua_State* L) try{
    auto& c=store;
    if(c.lua.gettop(L)!=5)return 0;
    auto k=po_key(L);if(k.empty())return 0;
    size_t len=0;
    auto before=c.lua.tolstring(L,5,&len);
    if(!before||std::string_view(before,len)!=k)return 0;
    auto p=c.lua.tolstring(L,4,&len);
    if(p&&len&&len<=(48u<<20)){
        if(ram::put(ram::Type::translation,k,{p,len}))++c.poSaves;
        summary();
    }
    return 0;
}catch(...){return 0;}
int po_load(lua_State* L) try {
    auto& c=store;
    auto k=po_key(L);if(k.empty())return 0;
    auto blob=ram::fetch(ram::Type::translation,k);
    if(blob.empty()){
        c.pushlstring(L,"",0);
        c.pushlstring(L,k.data(),k.size());
        return 2;
    }
    c.pushlstring(L,blob.data(),blob.size());
    ++c.poHits;summary();return 1;
}catch(...){return 0;}
} // anonymous namespace
int begin_cache(Simulation* sim,const Game* game,const HostV2* h,bool early)try{
    auto* L=sim->lua;
    auto& c=store;
    if(!L||!game||!h||!h->log||!h->bin_dir||!api_ok(&game->lua)||!game->pushlstring)return INVALID;
    fs::path data=fs::absolute(fs::path(reinterpret_cast<const char8_t*>(h->bin_dir))).parent_path()/"data";
    if(c.initialized&&c.loadedData!=data)return INVALID;
    if(c.vm){summary();stream_report("next_vm");}
    ++c.vm;c.lua=game->lua;c.log=h->log;
    auto& a=c.lua;
    int jit=0;
    profile::bind_vm(L,&c.lua,c.log);
    const LoadAPI watch{nullptr,nullptr,profile::tail_note};
    // LuaJIT2 must see the original require and kleiloadlua C closures when
    // it loads main.lua. The menu inventory is attached by fastjump later.
    auto attached=dst_attach_features(L,&a,&watch,&jit,!early);
    if(attached!=OK)return attached;
    c.log("runtime vm=%u global_jit=%d ds_module=%d",c.vm,jit,int(GetModuleHandleW(L"lua51DS.dll")||GetModuleHandleW(L"lua51DS_gengc.dll")));
    if(fs::exists(data/"scripts")||!setting("LOADPROF_PACK",1)){
        c.log("loose script path or pack disabled: stock loader");return OK;
    }
    if(c.pending)finish_pack(c);
    if(!c.initialized){
        c.loadedData=data;
        c.indexes.reserve(8);
        c.lookup.init(data);
        c.lookup.pathIssue=profile::path_check;
        stream_report("first_vm");
        auto bundles=data/L"databundles";
        auto start=std::chrono::steady_clock::now();
        bool handled=false;
        c.scripts=early::acquire(data,c.archive,c.log,&c.pending,setting("DSTFAST_WAIT_MS",12,180),&handled);
        if(!handled){
            c.scripts=dst_zip_open((bundles/"scripts.zip").c_str(),64ull<<20);
            if(c.scripts)c.archive=dst_archive_digest(c.scripts);
        }
        if(c.scripts)c.indexes.push_back(c.scripts);
        else if(!c.pending){c.initialized=handled;return NOT_FOUND;}
        for(auto file:{"images.zip","shaders.zip","bigportraits.zip","fonts.zip","anim_dynamic.zip","klump.zip","databundles.zip"})
            if(auto z=dst_zip_open((bundles/file).c_str(),0))c.indexes.push_back(z);
        c.initialized=true;
        if(c.pending)finish_pack(c);
        auto rc=handled?(c.pending?BUSY:c.scripts?OK:BAD_DATA):dst_prefetch_scripts(c.scripts);
        ZipStats z{};dst_zip_stats(c.scripts,&z);
        c.log("scripts.zip preload rc=%d files=%llu bytes=%llu ms=%.1f",rc,
               (unsigned long long)z.cached,(unsigned long long)z.bytes,
               std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
    }
    if(!c.pending&&!c.scripts)return NOT_FOUND;
    catalog::bind(data,c.log,(diagnostics::features.load()&1u)!=0);
    c.pushlstring=game->pushlstring;
    c.log("cache vm=%u source + data-only PO",c.vm);
    Frame frame(L,&a,c.log);
    int result=frame.run(scripts::load768513,"@dstfast/load768513.lua",[&](){
        a.pushcclosure(L,get_chunk,0);a.pushcclosure(L,exists,0);a.pushcclosure(L,stats,0);
        a.pushcclosure(L,phase,0);
        a.pushcclosure(L,po_load,0);a.pushcclosure(L,po_store,0);
        a.pushcclosure(L,clock_tag,0);a.pushcclosure(L,absent,0);
        traceRequests=setting("LOADPROF_TRACE_REQUESTS",0);
        a.pushstring(L,traceRequests?"1":"0");
        a.pushstring(L,setting("LOADPROF_CHECK_EXISTS",0)?"1":"0");
        a.pushstring(L,setting("LOADPROF_PO",1)?"1":"0");
        a.pushcclosure(L,read_chunk,0);a.pushcclosure(L,write_chunk,0);
        a.pushstring(L,setting("LOADPROF_CACHE",1)?"1":"0");
        a.pushstring(L,GetModuleHandleW(L"lua51DS.dll")?"lua51DS.dll":
            GetModuleHandleW(L"lua51DS_gengc.dll")?"lua51DS_gengc.dll":jit?"luajit":"puc");
        a.pushstring(L,early?"1":"0");
        a.pushcclosure(L,mod_access,0);
        return 17;
    });
    return result;
}catch(...){return FAILURE;}
}
