#include "work_budget.hpp"
#include "build_select.hpp"
#include <string_view>
#include "stream.hpp"
#include "catalog.hpp"
#include "profiler.hpp"
#include "lookup.hpp"
#include "schedule.hpp"
#include "diagnostics.hpp"
#include <libdeflate.h>
#include <windows.h>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <thread>
#include <vector>
#include <utility>
#include <cstdlib>
#include <memory>
#include <unordered_set>

namespace dst768513 {
namespace {
namespace fs=std::filesystem;
using Byte=unsigned char;
struct Decoder{
    libdeflate_decompressor* ctx=libdeflate_alloc_decompressor();
    ~Decoder(){libdeflate_free_decompressor(ctx);}
    bool decode(const Member& m,const Byte* src,Byte* dst) const {
        if(!ctx||!src||!dst||!m.bytes||!m.packed)return false;
        size_t consumed=0;
        return libdeflate_deflate_decompress_ex(ctx,src,m.packed,dst,m.bytes,&consumed,nullptr)==LIBDEFLATE_SUCCESS
               && consumed==m.packed && libdeflate_crc32(0,dst,m.bytes)==m.crc;
    }
};
std::atomic<uint64_t> inlines{0},bad{0};
#ifdef DSTFAST_PROFILE
// Only the explicitly selected profiling build logs the CRC and sizes. No file contents.
std::mutex captureMutex;
FILE* captureFile=nullptr;
void record(const Member& m) noexcept{
    std::lock_guard lock(captureMutex);
    if(captureFile)std::fprintf(captureFile,"%08x %u %u %u\n",m.crc,m.packed,m.bytes,m.offset);
}
#endif

struct Priority { const char* file; Member member; };
constexpr Priority priority[]={
#include "asset_order.inc"
};
constexpr size_t count=std::size(priority);
// A different build can change ZIP offsets without changing the executable
// layout. Keep original IDs so the RAM schedule can still be validated.
static const Priority& priority_for(int build,size_t id) noexcept{
    if(build==768736){
        switch(id){
#define FL_ASSET(slot,name,crc,compressed,raw,offset) \
        case slot: { \
            static_assert(std::string_view(priority[slot].file)==name); \
            static constexpr Priority entry{name,{crc,compressed,raw,offset}}; \
            return entry; \
        }
#define FL_RETIRED(slot,name) \
        case slot: { \
            static_assert(std::string_view(priority[slot].file)==name); \
            static constexpr Priority empty{nullptr,{}}; \
            return empty; \
        }
#include "../../profiles/768736/assets.inc"
#undef FL_RETIRED
#undef FL_ASSET
        default:break;
        }
    }
    return priority[id];
}
static const Priority& asset_at(size_t id) noexcept{
    return priority_for(fl_current_build(),id);
}
constexpr uint64_t mib=1ull<<20;
struct MemberHash{
    size_t operator()(const Member& m)const noexcept{
        return size_t(m.crc) ^ size_t(m.packed)*2654435761u ^ (size_t(m.offset)<<16) ^ m.bytes;
    }
};
struct Item {
    Byte* buffer=nullptr;
    bool requested=false;
};
using Clock=std::chrono::steady_clock;
// Workers often consume three members of the same animation ZIP. Retain only
// a few read handles. The read position is protected per archive.
struct Archive {
    HANDLE file=INVALID_HANDLE_VALUE;
    std::mutex cursor;
    const char* name;
    Archive(const fs::path& folder,const char* id):name(id){
        file=CreateFileW(win_path(folder/id).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    }
    ~Archive(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    bool read(const Member& m,Byte* dst){
        std::lock_guard guard(cursor);
        LARGE_INTEGER position{};position.QuadPart=m.offset;
        DWORD actual=0;
        return file!=INVALID_HANDLE_VALUE&&SetFilePointerEx(file,position,nullptr,FILE_BEGIN)&&
                ReadFile(file,dst,m.packed,&actual,nullptr)&&actual==m.packed;
    }
};
struct Archives {
    std::mutex guard;
    std::array<std::shared_ptr<Archive>,8> slots;
    size_t next=0;
    std::atomic<uint64_t> hits{0};
    std::shared_ptr<Archive> get(const fs::path& folder,const char* name){
        std::lock_guard lock(guard);
        for(auto& zip:slots)if(zip&&!std::strcmp(zip->name,name)){++hits;return zip;}
        auto fresh=std::make_shared<Archive>(folder,name);
        if(fresh->file!=INVALID_HANDLE_VALUE)slots[next++%slots.size()]=fresh;
        return fresh;
    }
    void clear(){
        std::lock_guard lock(guard);
        for(auto& slot:slots)slot.reset();
    }
};
struct Queue {
    Schedule<count> plan;
    Archives archives;
    bool train=true;
    const Priority& scheduled(size_t i)const{return asset_at(plan.order[i]);}
    fs::path source;
    Change animNotice,dataNotice;
    std::unordered_set<std::string> paths;
    std::unordered_map<Member,size_t,MemberHash> index;
    Item entries[count];
    std::mutex lock;
    std::condition_variable space;
    size_t next=0,floor=0,latest=0;
    uint64_t cap=0,peak=0,live=0,hits=0,bytes=0,evicted=0,decoded=0,failed=0,pending=0,different=0;
    unsigned working=0,workerLimit=0;
    bool end=false;
    uint64_t primed=0,primeHits=0;
    size_t prefix=0;
    Clock::time_point activity=Clock::now();
    struct Span{size_t start,length;};
    std::unique_ptr<Byte[]> arena;
    std::vector<Span> freeList;
    static uint64_t cost(const Member& m){
        return (uint64_t(m.packed)+m.bytes+63u)&~uint64_t(63);
    }
    bool initialize(size_t size){
        if(!size)return false;
        freeList.reserve(count+1);
        arena.reset(new(std::nothrow) Byte[size]);
        if(!arena)return false;
        cap=size;freeList.push_back({0,size});
        return true;
    }
    // Best fit within a single fixed allocation. Never request a second
    // allocation when an entry is fragmented or bigger than this window.
    Byte* take(size_t size){
        if(live+size>cap)return nullptr;
        auto best=freeList.end();
        for(auto i=freeList.begin();i!=freeList.end();++i){
            if(i->length>=size && (best==freeList.end()||i->length<best->length)){
                best=i;if(i->length==size)break;
            }
        }
        if(best==freeList.end())return nullptr;
        auto p=arena.get()+best->start;
        best->start+=size;best->length-=size;
        if(!best->length)freeList.erase(best);
        live+=size;peak=std::max(live,peak);
        return p;
    }
    void give(Byte* p,size_t size){
        size_t a=size_t(p-arena.get());
        auto nextFree=std::lower_bound(freeList.begin(),freeList.end(),a,
            [](Span s,size_t x){return s.start<x;});
        live-=size;
        if(nextFree!=freeList.end()&&a+size==nextFree->start){
            size+=nextFree->length;
            nextFree=freeList.erase(nextFree);
        }
        if(nextFree!=freeList.begin()&&(nextFree-1)->start+(nextFree-1)->length==a)
            (nextFree-1)->length+=size;
        else freeList.insert(nextFree,{a,size});
        if(end&&!live)arena.reset();
    }
    bool restart(){
        if(!end||!cap||working||live||arena)return false;
        freeList.clear();
        if(!initialize(cap))return false;
        for(auto& slot:entries)slot=Item{};
        plan.activate();
        next=floor=latest=prefix=0;
        end=false;
        activity=Clock::now();
        return true;
    }
    void drop_before(size_t i){
        const auto until=std::min(i,next);
        while(floor<until){
            auto& entry=entries[floor];
            if(entry.buffer){
                give(entry.buffer,cost(scheduled(floor).member));
                entry.buffer=nullptr;++evicted;
            }
            entry.requested=true;++floor;
        }
    }
    void stop(){
        end=true;drop_before(count);if(!live)arena.reset();space.notify_all();
    }
    size_t reserve(Byte*& buf){
        std::unique_lock guard(lock);
        while(!end && next<count){
            const auto& m=scheduled(next).member;
            auto need=cost(m);
            if(entries[next].requested||need>cap||!m.packed||!m.bytes){++next;continue;}
            if((buf=take(need)))return next++;
            if(latest>8)drop_before(latest-8);
            if((buf=take(need)))return next++;
            if(Clock::now()-activity>std::chrono::seconds(90)){stop();break;}
            space.wait_for(guard,std::chrono::seconds(2));
        }
        return count;
    }
    // Never wait on speculative decoding on the game's main thread.
    bool consume(const Member& m,const Byte* packed,Byte* output){
        auto pos=index.find(m);
        if(pos==index.end())return false;

        Byte* buf=nullptr;
        {
            std::lock_guard guard(lock);
            if(end)return false;
            if(train)plan.visit(pos->second);
            const auto i=size_t(plan.rank[pos->second]);
            auto& entry=entries[i];
            if(entry.requested)return false;
            entry.requested=true;
            activity=Clock::now();
            // A rare out-of-order request must not discard a whole window.
            if(i<next+128){
                latest=std::max(latest,i);
                if(latest>128)drop_before(latest-128);
                // Advance only past real requests. A single large lookup
                // must not skip yet-unrequested atlas or build members.
                while(next<count&&entries[next].requested)++next;
            }
            if(!entry.buffer){
                ++pending;
                space.notify_all();
                return false;
            }
            buf=std::exchange(entry.buffer,nullptr);
        }
        const bool same=std::memcmp(packed,buf,m.packed)==0;
        if(same)std::memcpy(output,buf+m.packed,m.bytes);
        {
            std::lock_guard guard(lock);
            give(buf,cost(m));
            if(same){
                ++hits;bytes+=m.bytes;
                if(size_t(plan.rank[pos->second])<prefix)++primeHits;
            }else ++different;
        }
        space.notify_all();return same;
    }
    bool read(const Priority& p,Decoder& decoder,Byte* buf){
        profile::prefetch(p.file);
        auto file=archives.get(source,p.file);
        return buf&&file->read(p.member,buf)&&decoder.decode(p.member,buf,buf+p.member.packed);
    }
    void worker() noexcept{
        Decoder decoder;
        for(;;){
            Byte* buf=nullptr;
            size_t i=reserve(buf);
            if(i==count)break;
            bool ok=false;
            try{
                work::Lease lane;
                ok=read(scheduled(i),decoder,buf);
            }catch(...){}
            std::lock_guard guard(lock);
            if(ok)++decoded;else ++failed;
            if(end||entries[i].requested||!ok){
                give(buf,cost(scheduled(i).member));
                space.notify_all();
            }else entries[i].buffer=buf;
        }
        std::lock_guard guard(lock);
        if(!--working)archives.clear();
    }
};
std::atomic<Queue*> queue{nullptr};
unsigned window_mb(unsigned requested,uint64_t& ram){
    MEMORYSTATUSEX m{};m.dwLength=sizeof m;
    ram=GlobalMemoryStatusEx(&m)?m.ullAvailPhys/mib:0;
    unsigned available=ram<2304?0:ram<4096?64:ram<8192?128:ram<12288?256:512;
    auto chosen=std::min(available,requested);
    if(!setting("LOADPROF_PREDECOMP",1))return 0;
    return chosen-catalog::dynamic_mb(chosen);
}
// Only the owner can publish a Queue to the renderer. The reader may fill
// a small prefix in the final arena before the native adapter is active.
// The handoff mutex is never held while reading or inflating data.
struct Staging {
    std::mutex guard;
    std::condition_variable changed;
    bool sealed=false;
    std::shared_ptr<Queue> candidate,live;
};
Staging& staging(){static auto* s=new Staging;return *s;}
std::string stream_counters(){
    auto* q=queue.load();
    if(!q)return {};
    std::lock_guard guard(q->lock);
    return " early_anim="+std::to_string(q->primed)+" early_anim_hits="+std::to_string(q->primeHits)+
           " anim_stream_hits="+std::to_string(q->hits)+" anim_wait_misses="+std::to_string(q->pending)+
           " anim_unused="+std::to_string(q->evicted)+" anim_bad="+std::to_string(q->failed+bad.load())+
           " anim_mismatch="+std::to_string(q->different)+" anim_peak="+std::to_string(q->peak)+
           " anim_live="+std::to_string(q->live)+" anim_cap="+std::to_string(q->cap);
}

void launch(Queue* q,Log log){
    for(unsigned i=0;i<q->workerLimit;++i){
        std::lock_guard guard(q->lock);
        try{std::thread([q](){q->worker();}).detach();++q->working;}
        catch(...){log("Could not start an additional prefetch worker");break;}
    }
}
} // namespace
// No renderer calls, no game addresses, no DLL exports, and no VM state.
void prime_stream(const fs::path& data,unsigned requested) noexcept try{
    auto& s=staging();
    uint64_t free=0;
    const unsigned chosen=window_mb(requested,free);
    if(!chosen||!setting("LOADPROF_INFLATE",1))return;
    auto q=std::make_shared<Queue>();
    q->source=data/L"anim";
    {
        std::lock_guard lock(s.guard);
        if(s.sealed||s.candidate||!q->initialize(uint64_t(chosen)*mib))return;
        s.candidate=q;
    }
    // Decode into thread-local scratch, then commit complete, verified bytes
    // in order. Never leave a partially decoded record in the consumer window.
    Decoder decoder;
    std::vector<Byte> scratch;
    const auto limit=std::min<uint64_t>(uint64_t(chosen)*mib/8,12*mib);
    size_t used=0;
    for(size_t i=0;i<count&&i<256;++i){
        const auto& p=asset_at(i);
        if(!p.file)break;
        const auto n=Queue::cost(p.member);
        if(!n||used+n>limit||n>2*mib)break;
        work::Lease lane;
        {std::lock_guard lock(s.guard);if(s.sealed)return;}
        scratch.resize(n);
        if(!q->read(p,decoder,scratch.data()))break;
        std::lock_guard lock(s.guard);
        if(s.sealed)return;
        auto dst=q->take(n);
        if(!dst)break;
        std::memcpy(dst,scratch.data(),p.member.packed+p.member.bytes);
        q->entries[i].buffer=dst;
        ++q->decoded;++q->primed;
        used+=n;
        q->prefix=q->next=i+1;
    }
}catch(...){}
void cancel_prime() noexcept{
    auto& s=staging();
    std::lock_guard lock(s.guard);
    s.sealed=true;s.candidate.reset();s.changed.notify_all();
}
// If a startup is abandoned after modmain, release the speculative window.
// This is called only from the background reader after all hints are sent.
void expire_prime() noexcept try{
    auto& s=staging();
    std::unique_lock lock(s.guard);
    if(s.candidate&&!s.changed.wait_for(lock,std::chrono::seconds(3),[&]{return s.sealed;})){
        s.sealed=true;s.candidate.reset();
    }
}catch(...){cancel_prime();}
bool known_animation(const std::string& p){
    auto* q=queue.load();
    return q&&p.starts_with("anim/")&&q->paths.contains(p)&&q->animNotice.clean()&&q->dataNotice.clean();
}
void prepare_stream(const fs::path& data,Log log) {
    if(queue.load())return;
#ifdef DSTFAST_PROFILE
    {std::lock_guard lock(captureMutex);
    captureFile=_wfopen((data.parent_path()/L"bin64/animation-order.txt").c_str(),L"wb");}
#endif
    uint64_t ram=0;
    auto chosen=window_mb(setting("DSTFAST_RAM_MB",setting("LOADPROF_PRE_BUDGET_MB",256,512),512),ram);
    auto& stage=staging();
    std::shared_ptr<Queue> candidate;
    {
        std::lock_guard guard(stage.guard);
        stage.sealed=true;
        candidate=std::move(stage.candidate);
        stage.changed.notify_all();
    }
    if(candidate&&(candidate->source!=data/L"anim"||candidate->cap!=uint64_t(chosen)*mib))candidate.reset();
    if(!candidate){
        candidate=std::make_shared<Queue>();
        candidate->source=data/L"anim";
        if(!candidate->initialize(uint64_t(chosen)*mib))chosen=0;
    }
    if(candidate->dataNotice.watch(data)&&candidate->animNotice.watch(candidate->source)){
        list_dir(candidate->source,[&](const wchar_t* file,DWORD flags){
            if(!(flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))){
                auto name=fs::path(file).u8string();
                if(name.ends_with(u8".zip"))candidate->paths.emplace("anim/"+std::string(name.begin(),name.end()));
            }
            return true;
        });
    }
    candidate->index.reserve(count);
    for(size_t i=0;i<count;i++){
        const auto& p=asset_at(i);
        if(p.file)candidate->index.emplace(p.member,i);
        candidate->plan.fingerprint=libdeflate_crc32(candidate->plan.fingerprint,&p.member,sizeof(Member));
    }
    candidate->train=setting("DSTFAST_LEARN",1);
    if(candidate->train&&candidate->plan.restore(memory.data)&&candidate->prefix){
        // A previous session can supply a different validated schedule.
        // Return the original slots before consuming a different order.
        for(size_t i=0;i<candidate->prefix;++i){
            auto& slot=candidate->entries[i];
            if(slot.buffer)candidate->give(slot.buffer,Queue::cost(asset_at(i).member));
            slot={};
        }
        candidate->next=candidate->prefix=0;
    }
    log("request order restored=%d learning=%d",int(candidate->plan.restored),int(candidate->train));
    const unsigned threads=chosen?std::clamp(setting("DSTFAST_WORKERS",setting("LOADPROF_PRE_THREADS",3,8),8),1u,
                      std::clamp(std::thread::hardware_concurrency()/2,1u,8u)):0;
    // The host keeps both plugin modules loaded for the lifetime of the game.
    // Queue storage survives until process shutdown; payloads are freed on
    // consumption, on entry into play, or after an idle timeout. No joins
    // or calls to the game from loader-lock shutdown.
    auto* q=candidate.get();
    stage.live=std::move(candidate);
    q->workerLimit=threads;
    queue.store(q);
    diagnostics::animation=stream_counters;
    log("animation RAM plan=%zu cap_MiB=%u workers=%u available_MiB=%llu",count,chosen,threads,ram);
    log("animation staged=%llu adopted=%zu",q->primed,q->prefix);
    launch(q,log);
}
bool decode_member(const Member& m,const Byte* data,Byte* out) noexcept{
#ifdef DSTFAST_PROFILE
    record(m);
#endif
    auto* q=queue.load();
    if(q&&profile::active()){
        auto it=q->index.find(m);
        profile::request(it==q->index.end()?nullptr:asset_at(it->second).file,m.crc,m.packed,m.bytes,m.offset);
    }
    if(q&&q->cap&&q->consume(m,data,out)){profile::decoded(m.bytes,true);return true;}
    if(catalog::consume(m,data,out)){profile::decoded(m.bytes,true);return true;}
    thread_local Decoder local;
    if(!local.decode(m,data,out)){++bad;profile::failed();return false;}
    ++inlines;profile::decoded(m.bytes,false);return true;
}
void stream_stats(Log log,const char* stage) noexcept{
#ifdef DSTFAST_PROFILE
    {std::lock_guard lock(captureMutex);if(captureFile)std::fflush(captureFile);}
#endif
    auto* q=queue.load();
    if(!q)return;
    std::unique_lock guard(q->lock);
    if(!std::strcmp(stage,"assets")&&!q->end){
        q->stop();
        if(q->train)q->plan.learn(memory.data);
        log("request order learned=%zu moved=%zu cycles=%zu archive_reuses=%llu",
            q->plan.used,q->plan.changed,q->plan.cycles,q->archives.hits.load());
    }
    // An idle menu may already have relinquished the window. On the next
    // VM transition, restart only after all previous readers are finished.
    if(!std::strcmp(stage,"next_vm")&&q->end&&q->workerLimit){
        MEMORYSTATUSEX status{};status.dwLength=sizeof status;
        if(GlobalMemoryStatusEx(&status)&&status.ullAvailPhys>q->cap+2048*mib&&q->restart()){
            log("RAM prefetch resumed on VM transition");
            guard.unlock();launch(q,log);guard.lock();
        }
    }
    log("RAM %s hits=%llu hit_bytes=%llu inline=%llu queued=%llu stale=%llu misses=%llu peak=%llu live=%llu active=%u mismatch=%llu pre_errors=%llu decode_errors=%llu",
        stage,q->hits,q->bytes,inlines.load(),q->decoded,q->evicted,q->pending,q->peak,q->live,
        q->working,q->different,q->failed,bad.load());
}
}
