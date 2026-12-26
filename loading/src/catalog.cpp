#include "resources.hpp"
#include "memory_budget.hpp"
#include "work_budget.hpp"
#include "catalog.hpp"
#include "catalog_plan.hpp"
#include "lookup.hpp"
#include "native_paths.hpp"
#include "ram_store.hpp"
#include "profiler.hpp"
#include "miniz.h"
#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <sstream>
#include <utility>
#include <limits>

namespace dst768513::catalog {
namespace {
using namespace path_index;
using Byte=unsigned char;
constexpr size_t MiB=1ull<<20;
constexpr size_t maxRead=16*MiB, maxCandidates=16384, maxNames=2*MiB;
constexpr size_t maxProfiles=12;
struct Stamp {
    uint64_t id{},written{},changed{},size{};
    DWORD volume{};
    bool operator==(const Stamp&)const=default;
};
bool stamp(HANDLE h,Stamp& s) {
    BY_HANDLE_FILE_INFORMATION i{};
    FILE_BASIC_INFO b{};
    if(h==INVALID_HANDLE_VALUE || GetFileType(h)!=FILE_TYPE_DISK ||
       !GetFileInformationByHandle(h,&i)||!GetFileInformationByHandleEx(h,FileBasicInfo,&b,sizeof b)||
       i.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE)||
       i.nNumberOfLinks!=1||i.nFileSizeHigh)return false;
    s={uint64_t(i.nFileIndexHigh)<<32|i.nFileIndexLow,uint64_t(b.LastWriteTime.QuadPart),
        uint64_t(b.ChangeTime.QuadPart),i.nFileSizeLow,i.dwVolumeSerialNumber};
    return s.id!=0&&s.size>0;
}
bool inspect(const fs::path& file,Stamp& s) {
    FileHandle h(CreateFileW(win_path(file).c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,
                OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    return stamp(h.h,s);
}
bool safeBase(fs::path d){
    if(!d.is_absolute()||d.root_name().native().size()!=2||!d.has_relative_path()||
        GetDriveTypeW(d.root_path().c_str())!=DRIVE_FIXED)return false;
    for(;d.has_relative_path();d=d.parent_path())if(!ordinary_dir(d))return false;
    return true;
}
bool regular(const fs::path& p){
    auto f=GetFileAttributesW(win_path(p).c_str());
    return f!=INVALID_FILE_ATTRIBUTES&&!(f&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE));
}
bool luaFile(View s){return s.ends_with(".lua");}
bool sourceFile(View s){return luaFile(s)||s.ends_with(".po");}
bool texture(View s){return s.ends_with(".tex")||s.ends_with(".xml")||s.ends_with(".dyn")||s.ends_with(".ksh");}
bool asset(View s){return s.ends_with(".zip")||texture(s);}
bool allowed(View s){return sourceFile(s)||asset(s);}
std::string keyFrom(View path){
    auto name=normalize(path,true);
    auto pos=name.find('/');
    if(pos==name.npos||pos>128||name.size()>2048||!allowed(View(name).substr(pos+1)))return {};
    return name;
}
struct Root {
    fs::path dir,archive,sealed;
    Stamp seal;
    bool validSeal()const{
        if(sealed.empty())return true;
        Stamp check;
        return inspect(sealed,check)&&check==seal;
    }
    Change changes,content;
    bool ugc=false;
};
struct Saved {
    std::shared_ptr<const std::string> text;
    Stamp stamp;
    std::string digest;
    bool archive=false;
};
struct Anim {
    Member m;
    // Only the optional observation is mutable. Byte storage never changes.
    mutable std::atomic<bool> noted{false};
    std::string key;
    // One immutable allocation. Publish only after extraction and the full
    // input copy have succeeded. CRC and packed bytes remain independent gates.
    std::unique_ptr<Byte[]> data;
};
struct Generation {
    std::atomic<bool> stop{false},busy{false},stale{false};
    std::mutex mu;
    std::atomic<uint64_t> animationHits{0};
    std::map<std::string,std::unique_ptr<Root>,std::less<>> roots;
    Change mods,workshops,archives,game,legacy,workshopParent;
    bool hasUGC=false,hasArchive=false,hasLegacy=false;
    std::atomic<bool> mediaReady{false};
    std::unordered_map<std::string,Saved> scripts;
    std::unordered_multimap<unsigned,std::shared_ptr<const Anim>> animation;
    std::vector<std::string> replay;
    std::deque<std::string> request;
    std::unordered_set<std::string> queued;
    std::shared_ptr<Plan> plan;
    std::string roster,role;
    uint64_t limit=0,scriptLimit=0,mediaLimit=0,scriptBytes=0,mediaBytes=0;
    size_t position=0;
    bool assets=false,scanned=false,learn=true;
    Snapshot stat{};
    ~Generation(){
        fl8::drop(fl8::CatalogText,scriptBytes);
        fl8::drop(fl8::CatalogMedia,mediaBytes);
    }
    bool alive()const noexcept{return !stop.load(std::memory_order_acquire);}
    void cancel() noexcept{
        if(!stop.exchange(true))work::wake_cancelled();
    }
    bool stable(const Root& r)const{
        return alive()&&!stale&&game.clean()&&mods.clean()&&(!r.ugc||
               (workshops.clean()&&workshopParent.clean()&&(!hasLegacy||legacy.clean())))&&
               (r.archive.empty()?r.changes.clean():archives.clean())&&r.validSeal();
    }
    Root* root(const std::string& k)const{
        auto i=roots.find(View(k).substr(0,k.find('/')));
        return i==roots.end()?nullptr:i->second.get();
    }
    fs::path locate(const std::string& k,const Root& r)const{
        if(!r.archive.empty())return r.archive;
        auto cut=k.find('/');
        if(cut==k.npos)return {};
        auto file=View(k).substr(cut+1);
        if(!unambiguous(r.dir,file))return {};
        auto p=physical(r.dir,file);
        for(auto d=p.parent_path();d!=r.dir;d=d.parent_path()){
            if(!d.has_relative_path()||!ordinary_dir(d))return {};
        }
        return p;
    }
    void count(uint64_t Snapshot::*field,uint64_t n=1){
        std::lock_guard guard(mu);stat.*field+=n;
    }
};
struct Manager {
    // Only lifecycle writers serialize directory scans. Readers take a short
    // snapshot under mu and cannot wait on Win32 watches, I/O or destruction.
    std::mutex lifecycle,mu;
    fs::path data;
    bool assetConsumer=false;
    bool bound=false; // guarded by lifecycle, not inferred from a nullable logger
    std::atomic<unsigned> callbacks{0}; // includes queued and retired generations
    Log logger=nullptr;
    uint64_t epoch=0;
    std::atomic<uint64_t> invalidations{0},profiles{0};
    std::deque<std::shared_ptr<Plan>> plans;
    // A finished catalog can be parked between VMs, never exposed to the
    // next one until Klei registers the same role and complete roster.
    std::shared_ptr<Generation> active,parked;
};
// The manager is held until process shutdown. Avoid a join under DllMain.
Manager& manager(){static auto* m=new Manager;return *m;}
std::shared_ptr<Generation> current(bool optional=false){
    auto& m=manager();
    std::unique_lock guard(m.mu,std::defer_lock);
    if(optional){if(!guard.try_lock())return {};}
    else guard.lock();
    return m.active;
}
// Writer holds lifecycle. Remove visibility first; release the old generation
// only after the publication lock is gone. Existing consumers keep a strong ref.
std::shared_ptr<Generation> unpublish(Manager& m){
    std::lock_guard guard(m.mu);
    return std::move(m.active);
}
void publishGeneration(Manager& m,std::shared_ptr<Generation> g){
    std::lock_guard guard(m.mu);
    m.active=std::move(g);
}
std::shared_ptr<Plan> profileFor(Manager& m,const std::string& key){
    auto& plans=m.plans;
    auto p=std::find_if(plans.begin(),plans.end(),[&](auto& e){return e->scope==key;});
    if(p!=plans.end()){
        auto found=*p;plans.erase(p);plans.push_front(found);return found;
    }
    auto plan=std::make_shared<Plan>();plan->scope=key;
    plans.push_front(plan);if(plans.size()>maxProfiles)plans.pop_back();
    m.profiles=plans.size();
    return plan;
}
bool validFolder(View f){
    return !f.empty()&&f.size()<=128&&f.find_first_of("/\\\t\r\n")==f.npos&&component(f)
        &&(!f.starts_with("workshop-")||valid_id(f.substr(9)));
}
std::unique_ptr<Root> openRoot(const fs::path& mods,const fs::path& ws,const std::string& folder){
    auto r=std::make_unique<Root>();
    auto dir=physical(mods,folder);
    if(dir.empty())return {};
    const auto archive=fs::path(dir.native()+L".zip");
    r->ugc=folder.starts_with("workshop-");
    if(r->ugc){
        if(ws.empty()||!absent_file(dir)||!absent_file(archive)||!absent_file(fs::path(dir.native()+L".bin")))return {};
        dir=physical(ws,View(folder).substr(9));
    }else if(absent_file(dir)&&regular(archive)&&absent_file(fs::path(dir.native()+L".bin"))){
        if(!inspect(archive,r->seal))return {};
        r->sealed=r->archive=archive;return r;
    }else if(!absent_file(archive)||!absent_file(fs::path(dir.native()+L".bin")))return {};
    if(!ordinary_dir(dir)||!regular(dir/L"modinfo.lua")||!regular(dir/L"modmain.lua")||
       !r->changes.watch(dir,true))return {};
    r->content.watch(dir,true,true);
    const auto manifest=dir/L"mod.manifest";
    if(!absent_file(manifest)){
        if(!regular(manifest)||!inspect(manifest,r->seal)||!ordinary_manifest(manifest))return {};
        r->sealed=manifest;
        if(!r->validSeal())return {};
    }
    r->dir=dir;return r;
}
bool readSource(const fs::path& file,Saved& saved){
    auto buf=std::make_shared<std::string>();
    dstfiles::ReadFileLock lock;
    if(!lock.read(file,DWORD(maxRead),*buf)||!stamp(lock.h,saved.stamp)||saved.stamp.size!=buf->size())return false;
    saved.digest=ram::digest(*buf);saved.text=std::move(buf);
    return !saved.digest.empty();
}
bool publish(Generation& g,const std::string& k,const Saved& saved){
    if(!g.alive()||!saved.text||saved.text->empty()||saved.digest.empty())return false;
    if(luaFile(k)&&(saved.text->find('\0')!=std::string::npos||
        saved.text->find('\x1b')!=std::string::npos||saved.text->starts_with("#!")))return false;
    std::lock_guard guard(g.mu);
    if(g.scriptBytes+saved.text->size()>g.scriptLimit||g.scripts.size()>=8192||!g.alive())return false;
    if(!g.scripts.emplace(k,saved).second)return false;
    g.scriptBytes+=saved.text->size();
    fl8::add(fl8::CatalogText,saved.text->size());
    ++g.stat.sources;
    if(saved.archive)++g.stat.packed;
    return true;
}
// Restrict archive parsing to small ordinary ZIPs. Reject an ambiguous archive
// completely, including duplicate, case-alias, traversal and encrypted entries.
struct Zip {
    mz_zip_archive z{};
    bool opened=false;
    ~Zip(){if(opened)mz_zip_reader_end(&z);}
    bool init(const std::string& bytes,std::vector<std::pair<std::string,mz_zip_archive_file_stat>>& entries) {
        opened=mz_zip_reader_init_mem(&z,bytes.data(),bytes.size(),MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)!=0;
        if(!opened||mz_zip_reader_get_num_files(&z)>8192)return false;
        std::unordered_set<std::string> names;
        for(mz_uint n=0;n<mz_zip_reader_get_num_files(&z);n++){
            mz_zip_archive_file_stat st{};
            if(!mz_zip_reader_file_stat(&z,n,&st)||st.m_is_encrypted)return false;
            if(st.m_is_directory)continue;
            auto length=mz_zip_reader_get_filename(&z,n,nullptr,0);
            if(!length||length>2049||!mz_zip_reader_is_file_supported(&z,n))return false;
            std::string name(length,'\0');
            if(mz_zip_reader_get_filename(&z,n,name.data(),length)!=length)return false;
            name.pop_back();
            auto key=data_key(name);
            if(key.empty()||key!=name||!names.insert(lower(key)).second)return false;
            entries.emplace_back(std::move(key),st);
        }
        return true;
    }
};
void preZip(Generation& g,const std::string& k,const fs::path& file,bool pack){
    std::string bytes;
    dstfiles::ReadFileLock lock;
    Stamp id{};
    if(!lock.read(file,32*MiB,bytes)||!stamp(lock.h,id))return;
    Zip zip;
    std::vector<std::pair<std::string,mz_zip_archive_file_stat>> list;
    if(!zip.init(bytes,list)){g.count(&Snapshot::failed);return;}
    // For folder.zip, accept a flat root or one exact enclosing folder.
    std::string prefix;
    if(pack){
        auto contains=[&](View key){return std::any_of(list.begin(),list.end(),[&](auto& i){return i.first==key;});};
        const bool flat=contains("modinfo.lua")&&contains("modmain.lua");
        const bool nested=contains(k+"/modinfo.lua")&&contains(k+"/modmain.lua");
        if(flat==nested)return;
        if(nested)prefix=k+"/";
    }
    size_t work=0;
    for(const auto& [path,st]:list){
        if(!g.alive()||work>=64*MiB)break;
        if(!st.m_uncomp_size||st.m_uncomp_size>maxRead||st.m_comp_size>maxRead)continue;
        const auto n=static_cast<size_t>(st.m_uncomp_size),packed=static_cast<size_t>(st.m_comp_size);
        if(pack){
            if(!path.starts_with(prefix)||!sourceFile(path)||g.scriptBytes+n>g.scriptLimit)continue;
            auto buf=std::make_shared<std::string>(n,'\0');work+=n;
            if(!mz_zip_reader_extract_to_mem(&zip.z,st.m_file_index,buf->data(),n,0)){
                g.count(&Snapshot::failed);continue;
            }
            publish(g,k+"/"+path.substr(prefix.size()),Saved{buf,id,ram::digest(*buf),true});
            continue;
        }
        if(st.m_method!=8||!packed||g.mediaBytes+n+packed>g.mediaLimit||
           st.m_local_header_ofs>bytes.size()||bytes.size()-st.m_local_header_ofs<30)continue;
        auto h=reinterpret_cast<const Byte*>(bytes.data())+st.m_local_header_ofs;
        if(std::memcmp(h,"PK\x03\x04",4)!=0)continue;
        const uint64_t off=st.m_local_header_ofs+30+(h[26]|(h[27]<<8))+(h[28]|(h[29]<<8));
        if(off>bytes.size()||packed>bytes.size()-off)continue;
        auto a=std::make_shared<Anim>();
        a->m={st.m_crc32,uint32_t(packed),uint32_t(n),uint32_t(off)};
        a->key=k;
        a->data=std::make_unique_for_overwrite<Byte[]>(n+packed);work+=n;
        if(!mz_zip_reader_extract_to_mem(&zip.z,st.m_file_index,a->data.get()+packed,n,0)){
            g.count(&Snapshot::failed);continue;
        }
        if(!g.alive()||g.stale)break;
        std::memcpy(a->data.get(),bytes.data()+off,packed);
        std::lock_guard guard(g.mu);
        if(!g.alive()||g.animation.size()>=4096)break;
        g.animation.emplace(a->m.crc,a);
        g.mediaReady.store(true,std::memory_order_release);
        g.mediaBytes+=n+packed;++g.stat.animationJobs;
        fl8::add(fl8::CatalogMedia,n+packed);
    }
}
void hintTexture(Generation& g,const fs::path& file){
    FileHandle h(CreateFileW(win_path(file).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
           OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    Stamp id{};
    if(!stamp(h.h,id)||id.size>64*MiB)return;
    size_t n=size_t(std::min<uint64_t>({id.size,4*MiB,g.mediaLimit*2-g.stat.hintBytes}));
    if(!n)return;
    HANDLE m=CreateFileMappingW(h.h,nullptr,PAGE_READONLY,0,0,nullptr);
    if(!m)return;
    void* p=MapViewOfFile(m,FILE_MAP_READ,0,0,n);
    CloseHandle(m);if(!p)return;
    WIN32_MEMORY_RANGE_ENTRY r{p,n};
    bool ok=PrefetchVirtualMemory(GetCurrentProcess(),1,&r,0)!=FALSE;
    UnmapViewOfFile(p);
    if(ok){g.count(&Snapshot::textureHints);g.count(&Snapshot::hintBytes,n);}
}
struct Jobs {
    std::unordered_set<std::string> seen;
    std::vector<std::string> names;
    size_t bytes=0;
    bool full()const{return names.size()>=maxCandidates||bytes>=maxNames;}
    bool add(const std::string& k){
        if(!full()&&k.size()<=2048&&seen.insert(k).second){
            names.push_back(k);bytes+=k.size();return true;
        }
        return false;
    }
};
void enumerate(Generation& g,const std::string& folder,Root& r,Jobs& jobs){
    if(!r.archive.empty()){jobs.add(folder);return;}
    std::deque<std::pair<fs::path,std::string>> pending{{r.dir,folder}};
    size_t files=0,dirs=1;
    while(g.stable(r)&&!pending.empty()&&!jobs.full()&&files<8192){
        auto [base,prefix]=std::move(pending.front());pending.pop_front();
        list_dir(base,[&](const wchar_t* fname,DWORD flags){
            if(!g.alive()||jobs.full()||++files>8192)return false;
            if(flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_SYSTEM))return true;
            auto n=utf8(fname);
            if(n.empty()||n[0]=='.'||!component(n))return true;
            auto k=prefix+"/"+n;
            if(k.size()>2048)return true;
            if(flags&FILE_ATTRIBUTE_DIRECTORY){
                if(dirs<512&&std::count(k.begin(),k.end(),'/')<=16&&!n.starts_with("node_modules")&&n!="bin64"&&n!="deps"){
                    pending.emplace_back(base/fname,std::move(k));++dirs;
                }
            }else if(sourceFile(n)||(g.assets&&asset(n)))jobs.add(k);
            return true;
        });
    }
}
void prepare(Generation& g,const std::string& k){
    if(!g.alive()||g.stale||(!sourceFile(k)&&k.find('/')!=k.npos&&!g.assets))return;
    work::Lease lane(work::Kind::Catalog,[&]() noexcept{return g.alive()&&!g.stale;});
    if(!lane||!g.alive()||g.stale)return;
    auto r=g.root(k);
    if(!r||!g.stable(*r))return;
    bool pack=!r->archive.empty();
    if(pack&&k.find('/')!=k.npos)return;
    const auto p=g.locate(k,*r);
    if(p.empty()||!regular(p))return;
    if(pack){preZip(g,k,p,true);return;}
    if(sourceFile(k)){
        if(g.scriptBytes>=g.scriptLimit)return;
        Saved s;if(readSource(p,s)&&g.stable(*r))publish(g,k,s);
    }else if(g.assets&&texture(k)&&g.stat.hintBytes<2*g.mediaLimit)hintTexture(g,p);
    else if(g.assets&&k.ends_with(".zip")&&g.mediaBytes<g.mediaLimit)preZip(g,k,p,false);
}
void fill(Generation& g){
    Jobs jobs;
    if(!g.scanned){
        // Only the previously observed paths of this exact roster come first.
        for(const auto& k:g.replay)if(g.root(k)&&jobs.add(k))g.count(&Snapshot::replayed);
        for(const auto& [folder,r]:g.roots){
            if(!r->archive.empty())jobs.add(folder);
            else for(auto name:{"/modmain.lua","/modworldgenmain.lua"})jobs.add(folder+name);
        }
        size_t i=0;
        auto pump=[&]{
            while(i<jobs.names.size()&&g.alive()){
                if((i&63)==0){
                    MEMORYSTATUSEX m{};m.dwLength=sizeof m;
                    if(!GlobalMemoryStatusEx(&m)||m.ullAvailPhys<768*MiB){g.cancel();break;}
                }
                prepare(g,jobs.names[i++]);
            }
        };
        pump();
        for(auto& [folder,r]:g.roots){
            if(!g.alive()||jobs.full())break;
            enumerate(g,folder,*r,jobs);
            // Preserve the observed order at the head of the queue.
            // UI shader definitions and atlases should be in RAM before
            // their textures. Process the remaining entries in stable order.
            auto tier=[](const std::string& k){
                if(k.ends_with(".ksh")||k.ends_with(".xml"))return 0;
                if(sourceFile(k))return 1;
                if(k.ends_with(".tex")||k.ends_with(".dyn"))return 2;
                return 3;
            };
            std::stable_sort(jobs.names.begin()+i,jobs.names.end(),
                [&](const auto& a,const auto& b){return tier(a)<tier(b);});
            g.count(&Snapshot::priorityJobs,jobs.names.size()-i);
            pump();
        }
        g.scanned=true;
    }
    for(;;){
        std::string k;
        {
            std::lock_guard guard(g.mu);
            if(g.request.empty()||!g.alive()){g.busy=false;break;}
            k=std::move(g.request.front());g.request.pop_front();
        }
        if(!jobs.seen.contains(k))prepare(g,k);
    }
}
void CALLBACK worker(PTP_CALLBACK_INSTANCE instance,void* context){
    std::unique_ptr<std::shared_ptr<Generation>> ptr(static_cast<std::shared_ptr<Generation>*>(context));
    auto& g=**ptr;
    CallbackMayRunLong(instance);
    try{
        if(g.alive())fill(g);else g.busy=false;
    }catch(...){g.count(&Snapshot::failed);g.busy=false;}
    ptr.reset(); // drop this generation before signalling quiescence
    manager().callbacks.fetch_sub(1,std::memory_order_release);
}
void start(const std::shared_ptr<Generation>& g){
    if(!g->alive()||g->stale||g->busy.exchange(true))return;
    auto& callbacks=manager().callbacks;
    callbacks.fetch_add(1,std::memory_order_acq_rel);
    try{
        auto arg=std::make_unique<std::shared_ptr<Generation>>(g);
        // All native callbacks, including worker code, must outlive a closing VM.
        HMODULE self{};
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
              reinterpret_cast<LPCWSTR>(&worker),&self)&&g->alive()){
            // Ownership must transfer BEFORE a callback can run and destroy it.
            auto* data=arg.release();
            if(TrySubmitThreadpoolCallback(worker,data,nullptr))return;
            arg.reset(data);
        }
    }catch(...){}
    g->busy=false;g->count(&Snapshot::failed);
    callbacks.fetch_sub(1,std::memory_order_release);
}
void touch(const std::shared_ptr<Generation>& g,const std::string& k,bool request){
    if(!g->alive()||g->stale)return;
    if(g->learn)g->plan->learn(k);
    if(!request||!g->assets||!asset(k))return;
    bool launch=false;
    {
        std::lock_guard guard(g->mu);
        if(!g->alive()||g->stale)return;
        if(g->queued.size()<maxLearn&&g->queued.insert(k).second){
            g->request.push_back(k);
            launch=!g->busy;
        }
    }
    if(launch)start(g);
}
} // namespace

unsigned dynamic_mb(unsigned total){
    return ram_budget::dynamicMB(total,setting("DSTFAST_DYNAMIC",1));
}
static bool parkable(const std::shared_ptr<Generation>& old){
    // Rebinding changes the epoch, so no callback may still see this instance.
    if(!old||old.use_count()!=1||old->busy||!old->alive()||old->stale||
       old->roots.empty()||!setting("DSTFAST_REBIND",1))return false;
    std::lock_guard guard(old->mu);
    return old->scanned&&!old->stat.refused;
}
void suspend_vm() noexcept{
    auto& m=manager();
    std::shared_ptr<Generation> old;
    std::lock_guard owner(m.lifecycle);
    m.bound=false;
    old=unpublish(m);
    {std::lock_guard lock(m.mu);m.logger=nullptr;}
    if(!old)return;
    if(!m.parked&&parkable(old))m.parked=std::move(old);
    else old->cancel();
}
void bind(const fs::path& data,Log log,bool assets){
    auto& m=manager();
    std::shared_ptr<Generation> previous,old;
    std::lock_guard owner(m.lifecycle);
    // close_state can arrive long before the next begin_cache. If it
    // already parked an idle catalog, preserve it only for this same root.
    if(m.active||m.data!=data||m.assetConsumer!=assets){
        previous=std::move(m.parked);
        if(previous)previous->cancel();
    }
    old=unpublish(m);
    if(old){
        if(m.data==data&&m.assetConsumer==assets&&parkable(old))m.parked=std::move(old);
        else old->cancel();
    }
    if(m.data!=data){m.plans.clear();m.profiles=0;}
    m.data=data;m.assetConsumer=assets;m.bound=true;
    {std::lock_guard lock(m.mu);m.logger=log;}
}
static bool selectRoster(View role,View roster,const Generation* expected)try{
    if(role.empty()||role.size()>48||roster.size()>128*1024||!setting("DSTFAST_CATALOG",1))return false;
    std::map<std::string,std::string> folders;
    auto rest=roster;
    while(!rest.empty()){
        const auto end=rest.find('\n');
        auto row=rest.substr(0,end);
        size_t tab=row.find('\t');
        if(tab==row.npos||tab>128||row.size()>384||!validFolder(row.substr(0,tab))||
           folders.size()>=512||row.find('\0')!=row.npos)return false;
        if(!folders.emplace(std::string(row.substr(0,tab)),std::string(row.substr(tab+1))).second)return false;
        if(end==rest.npos)break;
        rest.remove_prefix(end+1);
    }
    std::string normalized;
    for(auto& [folder,tag]:folders)normalized+=folder+"\t"+tag+"\n";
    auto& m=manager();auto g=std::make_shared<Generation>();
    std::shared_ptr<Generation> old;
    {
        std::unique_lock owner(m.lifecycle,std::defer_lock);
        // Invalidation of an older roster must never replace a newer VM.
        if(expected){
            if(!owner.try_lock()||m.active.get()!=expected)return false;
        }else owner.lock();
        // A delayed roster request must not resurrect a suspended VM.
        if(!m.bound)return false;
        if(m.parked){
            auto prior=std::move(m.parked);
            MEMORYSTATUSEX avail{};avail.dwLength=sizeof avail;
            bool resume=prior->role==role&&prior->roster==normalized&&!prior->busy&&
                        prior->learn==bool(setting("DSTFAST_LEARN",1))&&
                        GlobalMemoryStatusEx(&avail)&&avail.ullAvailPhys>prior->limit+1024*MiB;
            if(resume)for(auto& [_,r]:prior->roots){
                if(!prior->stable(*r)||(r->archive.empty()&&!r->content.clean())){resume=false;break;}
            }
            if(resume){
                std::lock_guard hold(prior->mu);
                std::lock_guard history(prior->plan->mu);
                prior->replay=prior->plan->order;
                prior->position=0;
                prior->stat.replayed=prior->replay.size();
                prior->stat.epoch=++m.epoch;
                ++prior->stat.rebinds;
                prior->stat.retainedSources+=prior->scripts.size();
                publishGeneration(m,std::move(prior));
                return true;
            }
            prior->cancel();
        }
        if(m.active&&m.active->alive()&&!m.active->stale&&m.active->roster==normalized&&m.active->role==role){
            bool clean=true;
            for(auto& [_,r]:m.active->roots)if(!m.active->stable(*r)){clean=false;break;}
            if(clean)return true;
        }
        old=unpublish(m);
        if(old)old->cancel();
        auto mods=m.data.parent_path()/L"mods";
        if(!safeBase(m.data)||!safeBase(mods)||!g->game.watch(m.data.parent_path())||!g->mods.watch(mods))return false;
        auto ws=workshop_dir(m.data);
        auto old=m.data.parent_path()/L"cached_mods";
        if(!ws.empty()&&(!safeBase(ws)||!g->workshops.watch(ws)||!g->workshopParent.watch(ws.parent_path())))ws.clear();
        if(!ws.empty()&&!absent_file(old)){
            if(!g->legacy.watch(old))ws.clear();
            else g->hasLegacy=true;
        }
        for(const auto& [folder,_]:folders){
            if(folder.starts_with("workshop-")&&!absent_file(old)){
                auto id=folder.substr(9);
                if(!ordinary_dir(old)||!absent_file(old/id)||!absent_file(old/(id+".zip"))||!absent_file(old/(id+".bin")))continue;
            }
            auto r=openRoot(mods,ws,folder);if(!r)continue;
            if(!r->archive.empty()&&!g->hasArchive){
                if(!g->archives.watch(mods,false))continue;
                g->hasArchive=true;
            }
            g->hasUGC|=r->ugc;
            g->roots.emplace(folder,std::move(r));
        }
        g->stat.epoch=++m.epoch;
        g->stat.roots=g->roots.size();
        g->stat.refused=folders.size()-g->roots.size();
        g->roster=normalized;g->role=role;
        g->learn=setting("DSTFAST_LEARN",1);
        g->plan=profileFor(m,std::string(role)+"\n"+normalized);
        if(g->learn){std::lock_guard lock(g->plan->mu);g->replay=g->plan->order;}
        MEMORYSTATUSEX mem{};mem.dwLength=sizeof mem;
        const auto free=GlobalMemoryStatusEx(&mem)?mem.ullAvailPhys/MiB:0;
        const auto plan=ram_budget::split(free,
            setting("DSTFAST_RAM_MB",setting("LOADPROF_PRE_BUDGET_MB",256,512),512),
            m.assetConsumer&&role!="shard"&&setting("DSTFAST_ASSETS",1)&&setting("LOADPROF_PREDECOMP",1),
            setting("DSTFAST_DYNAMIC",1));
        g->scriptLimit=plan.scripts*MiB;
        g->mediaLimit=plan.catalog*MiB;
        g->assets=g->mediaLimit>0;
        g->limit=g->scriptLimit+g->mediaLimit;
        publishGeneration(m,g);
    }
    if(!g->roots.empty()&&g->limit)start(g);
    report("roster");
    return true;
}catch(...){return false;}
bool select(View role,View roster){return selectRoster(role,roster,nullptr);}

std::string qualify(View path,View manifest,View relative){
    auto k=keyFrom(path);
    if(k.empty())return {};
    auto split=k.find('/');
    if(!manifest.empty()&&manifest!=View(k).substr(0,split))return {};
    if(!relative.empty()&&data_key(relative)!=View(k).substr(split+1))return {};
    auto g=current();
    if(!g)return {};
    auto* r=g->root(k);
    if(!r)return {};
    if(!g->stable(*r)){
        if(!g->stop.exchange(true)){
            auto& m=manager();
            work::wake_cancelled();
            ++m.invalidations;
            selectRoster(g->role,g->roster,g.get());
        }
        return {};
    }
    auto p=g->locate(k,*r);
    if(p.empty())return {};
    if(!r->archive.empty()){
        std::lock_guard guard(g->mu);
        if(!g->scripts.contains(k))return {};
    }else if(!regular(p))return {};
    // This is an identity for a request the game may approve. It is never
    // proof of permission to open a file from a mod or its manifest.
    if(!g->alive()||g->stale)return {};
    return std::to_string(g->stat.epoch)+":"+k;
}
void observe(View path){
    auto g=current();auto k=keyFrom(path);if(!g||k.empty())return;
    auto* r=g->root(k);if(r&&g->stable(*r))touch(g,k,true);
}
Source source(View path,bool allowDirect){
    auto g=current();
    if(!g||!g->alive()||g->stale)return {};
    auto k=keyFrom(path);
    if(!sourceFile(k))return {};
    auto* r=g->root(k);if(!r||!g->stable(*r))return {};
    auto file=g->locate(k,*r);if(file.empty())return {};
    Saved item;
    {
        std::lock_guard guard(g->mu);
        auto i=g->scripts.find(k);
        if(i!=g->scripts.end())item=i->second;
    }
    if(item.text){
        Stamp check;
        if(!inspect(file,check)||!(item.stamp==check)||!g->stable(*r)){
            g->count(&Snapshot::changed);g->stale=true;work::wake_cancelled();return {};
        }
        g->count(&Snapshot::sourceHits);
    }else{
        if(!allowDirect||!r->archive.empty()||!readSource(file,item)||!g->stable(*r))return {};
        g->count(&Snapshot::lateReads);
    }
    touch(g,k,false);
    if(!g->alive()||g->stale)return {};
    return {item.text,std::to_string(g->stat.epoch)+":"+item.digest,item.digest,item.archive};
}
bool consume(const Member& m,const Byte* bytes,Byte* dest) noexcept try{
    if(!bytes||!dest)return false;
    auto g=current(true);
    if(!g||!g->mediaReady.load(std::memory_order_acquire)||!g->alive()||g->stale)return false;
    std::shared_ptr<const Anim> hit;
    {
        std::unique_lock lock(g->mu,std::try_to_lock);
        if(!lock.owns_lock())return false;
        auto [i,end]=g->animation.equal_range(m.crc);
        for(;i!=end;++i){
            const auto& a=*i->second;
            if(a.m==m){
                // Ambiguity is rare. Defer to the normal decoder rather than
                // comparing potentially large inputs under the catalog lock.
                if(hit)return false;
                hit=i->second;
            }
        }
    }
    if(!hit||!g->alive()||g->stale||std::memcmp(hit->data.get(),bytes,m.packed))return false;
    std::memcpy(dest,hit->data.get()+m.packed,m.bytes);
    g->animationHits.fetch_add(1,std::memory_order_relaxed);
    if(g->learn)g->plan->noteHit(hit->key,hit->noted);
    return true;
}catch(...){return false;}
void retire() noexcept{
    auto& m=manager();
    std::shared_ptr<Generation> active,parked;
    std::lock_guard owner(m.lifecycle);
    active=unpublish(m);parked=std::move(m.parked);
    if(active)active->cancel();
    if(parked)parked->cancel();
}
bool idle() noexcept{
    auto g=current();
    return (!g||!g->busy)&&!manager().callbacks.load(std::memory_order_acquire);
}
void mark(char tag){
    auto g=current();if(!g)return;
    switch(tag){
    case 'V':g->count(&Snapshot::verified);break;
    case 'P':g->count(&Snapshot::promoted);break;
    case 'D':g->count(&Snapshot::direct);break;
    case 'J':g->count(&Snapshot::prepared);break;
    case 'C':g->count(&Snapshot::consumed);break;
    case 'F':g->count(&Snapshot::bypassed);break;
    case 'X':g->count(&Snapshot::refused);break;
    }
}
std::string next(){
    auto g=current();if(!g)return {};
    std::lock_guard guard(g->mu);
    while(g->position<g->replay.size()){
        const auto& k=g->replay[g->position++];
        if(luaFile(k)&&g->scripts.contains(k))return "../mods/"+k;
    }
    return {};
}
Snapshot stats(){
    auto g=current();if(!g)return {};
    auto& m=manager();
    std::lock_guard guard(g->mu);
    std::lock_guard plan(g->plan->mu);
    auto s=g->stat;s.busy=g->busy;s.budget=g->limit;
    s.animationHits=g->animationHits.load(std::memory_order_relaxed);
    s.learned=g->plan->order.size();s.unique=m.profiles.load();
    s.invalidated=m.invalidations;s.bytes=g->scriptBytes+g->mediaBytes;
    return s;
}
std::string counters(){
    const auto s=stats();
    std::ostringstream o;
    o<<"epoch="<<s.epoch<<" mods="<<s.roots<<" profiles="<<s.unique<<" learned="<<s.learned
     <<" replay="<<s.replayed<<" sources="<<s.sources<<" packed="<<s.packed
     <<" source_hits="<<s.sourceHits<<" demand="<<s.lateReads<<" verified="<<s.verified
     <<" exists_hits="<<s.promoted<<" prepared="<<s.prepared<<" compiled_hits="<<s.consumed
     <<" direct_ram="<<s.direct<<" texture_hints="<<s.textureHints<<" texture_bytes="<<s.hintBytes<<" anim_ready="<<s.animationJobs
     <<" anim_hits="<<s.animationHits<<" stale="<<s.changed<<" resets="<<s.invalidated
     <<" denied="<<s.refused<<" bypass="<<s.bypassed<<" failed="<<s.failed<<" bytes="<<s.bytes
     <<" limit="<<s.budget<<" busy="<<int(s.busy)
     <<" rebinds="<<s.rebinds<<" retained_sources="<<s.retainedSources<<" ordered_jobs="<<s.priorityJobs;
    return o.str();
}
void report(const char* stage){
    auto& m=manager();Log log=nullptr;
    {std::lock_guard guard(m.mu);log=m.logger;}
    if(log)log("mod catalog %s %s",stage,counters().c_str());
}
}
