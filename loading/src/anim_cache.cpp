#include "resources.hpp"
#include "memory_budget.hpp"
#include "work_budget.hpp"
#include "build_select.hpp"
#include <string_view>
#include "stream.hpp"
#include "client_buffer.hpp"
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
    if(flprofile::has(build,FL_CAP_ASSET_PATCH)){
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
        switch(build){
        case 768999:
            switch(id){
#include "../../profiles/768999/assets.inc"
            default:break;
            }
            // All other members retain the 768736 schedule, including its retired slot.
            [[fallthrough]];
        case 768736:
            switch(id){
#include "../../profiles/768736/assets.inc"
            default:break;
            }
            break;
        default:break;
        }
#undef FL_RETIRED
#undef FL_ASSET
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
    std::atomic<bool> requested{false};
    void reset(){buffer=nullptr;requested.store(false,std::memory_order_relaxed);}
};
using Clock=std::chrono::steady_clock;
// Workers often consume three members of the same animation ZIP. Retain only
// a few read handles. The read position is protected per archive.
struct Archive {
    HANDLE file=INVALID_HANDLE_VALUE;
    std::mutex cursor;
    const char* name;
    std::once_flag opened;
    explicit Archive(const char* id):name(id){}
    void open(const fs::path& folder){
        // Only readers of the same ZIP share an open operation. Unrelated
        // archives can progress while this thread waits for the filesystem.
        std::call_once(opened,[&]{
            file=CreateFileW(win_path(folder/name).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                             nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        });
    }
    ~Archive(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    bool read(const Member& m,Byte* dst){
        std::lock_guard guard(cursor);
        // The handle is synchronous. Pass the absolute offset with the read
        // so a member requires one call and cannot inherit another's cursor.
        OVERLAPPED at{};at.Offset=m.offset;
        DWORD actual=0;
        return file!=INVALID_HANDLE_VALUE&&ReadFile(file,dst,m.packed,&actual,&at)&&actual==m.packed;
    }
};
struct Archives {
    std::mutex guard;
    std::array<std::shared_ptr<Archive>,8> slots;
    size_t next=0;
    std::atomic<uint64_t> hits{0};
    std::shared_ptr<Archive> get(const fs::path& folder,const char* name){
        std::shared_ptr<Archive> result,retired;
        {
            std::lock_guard lock(guard);
            for(auto& zip:slots)if(zip&&!std::strcmp(zip->name,name)){++hits;result=zip;break;}
            if(!result){
                result=std::make_shared<Archive>(name);
                retired=std::exchange(slots[next++%slots.size()],result);
            }
        }
        retired.reset(); // CloseHandle outside the shared table lock.
        result->open(folder);
        if(result->file==INVALID_HANDLE_VALUE){
            std::lock_guard lock(guard);
            for(auto& slot:slots)if(slot==result)slot.reset(); // allow retry
        }
        return result;
    }
    void drain(decltype(slots)& retired){
        std::lock_guard lock(guard);
        slots.swap(retired);
    }
};
struct Queue {
    Schedule<count> plan;
    Archives archives;
    bool train=true;
    const int build=fl_current_build();
    const Priority& scheduled(size_t i)const{return priority_for(build,plan.order[i]);}
    fs::path source;
    Change animNotice,dataNotice;
    std::unordered_set<std::string,path_index::TextHash,std::equal_to<>> paths;
    std::unordered_map<Member,size_t,MemberHash> index;
    Item entries[count];
    std::mutex lock;
    std::condition_variable space;
    size_t next=0,floor=0,latest=0;
    uint64_t cap=0,peak=0,live=0,hits=0,bytes=0,evicted=0,decoded=0,failed=0,pending=0,different=0;
    unsigned working=0,workerLimit=0,sleeping=0;
    bool end=false,parked=false;
    // A sealed queue has no producer left. Consumers can still read spans
    // already reserved. Only the last worker may decommit unused pages.
    bool waitingTail=false,returningPages=false,tailOnly=false;
    size_t returnedBytes=0,tailLive=0;
    Clock::time_point handoffUntil{};
    // A handoff contains only base-game compressed bytes and their verified
    // output. No Lua objects, mod views or game allocator pointers cross it.
    void park() noexcept{
        parked=true;
        handoffUntil=Clock::now()+std::chrono::seconds(3);
        space.notify_all();
    }
    bool adopt() noexcept{
        if(!parked||end||Clock::now()>=handoffUntil)return false;
        parked=false;
        activity=Clock::now();
        space.notify_all();
        return true;
    }
    // Readers on a retired VM avoid the index and mutex. Workers can drop
    // obsolete jobs before opening an archive or inflating its member.
    std::atomic<bool> accepting{false};
    uint64_t skipped=0,skippedBytes=0;
    uint64_t primed=0,primeHits=0,primeBytes=0;
    size_t prefix=0;
    Clock::time_point activity=Clock::now();
    struct Span{size_t start,length;};
    // Large fixed window. Return pages to Windows instead of relying on
    // the host heap's retention policy across repeated VM transitions.
    struct Release {
        size_t size;
        void operator()(Byte* p) const noexcept{
            if(p && VirtualFree(p,0,MEM_RELEASE))fl8::drop(fl8::Animation,size);
        }
    };
    using Arena=std::unique_ptr<Byte[],Release>;
    Arena arena;
    std::vector<Span> freeList;
    static uint64_t cost(const Member& m){
        return (uint64_t(m.packed)+m.bytes+63u)&~uint64_t(63);
    }
    bool initialize(size_t size){
        if(!size)return false;
        freeList.reserve(count+1);
        arena.reset(static_cast<Byte*>(VirtualAlloc(nullptr,size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE)));
        if(!arena)return false;
        arena.get_deleter().size=size;
        fl8::add(fl8::Animation,size);
        tailOnly=false;returnedBytes=tailLive=0;
        cap=size;freeList.push_back({0,size});
        accepting.store(true,std::memory_order_release);
        return true;
    }
    // Best fit within a single fixed allocation. Never request a second
    // allocation when an entry is fragmented or bigger than this window.
    Byte* take(size_t size){
        if(tailOnly||end||live+size>cap)return nullptr;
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
    Arena give(Byte* p,size_t size){
        if(end||tailOnly){
            // The final worker pins the reservation during decommit.
            // Span ownership is independent of queue/VM lifetime.
            live-=size;
            return live||returningPages?Arena{}:std::move(arena);
        }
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
        return {};
    }
    bool restart(){
        if(!end||!cap||working||live||arena)return false;
        freeList.clear();
        if(!initialize(cap))return false;
        for(auto& slot:entries)slot.reset();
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
    Arena stop(){
        if(end)return {};
        accepting.store(false,std::memory_order_release);
        end=true;parked=false;
        work::wake_cancelled();
        // Retire the unused tail in one pass. Only outstanding readers own
        // live spans after this point. The last owner frees outside lock.
        if(!returningPages)freeList.clear();
        while(floor<next){
            auto& entry=entries[floor];
            if(std::exchange(entry.buffer,nullptr)){
                live-=cost(scheduled(floor).member);
                ++evicted;
            }
            entry.requested=true;
            ++floor;
        }
        space.notify_all();
        return live||returningPages?Arena{}:std::move(arena);
    }
    // Backend startup can request a group of neighbours in a different
    // order from the trace. Evict only until this particular span fits.
    // Never grow the arena or wait on a worker from the game thread.
    Byte* make_space(size_t need){
        if(auto* p=take(need))return p;
        const auto limit=latest>8?std::min(latest-8,next):0;
        while(floor<limit){
            const bool occupied=entries[floor].buffer!=nullptr;
            drop_before(floor+1);
            if(occupied&&live+need<=cap){
                if(auto* p=take(need))return p;
            }
        }
        return nullptr;
    }
    size_t reserve(Byte*& buf){
        Arena retired;
        std::unique_lock guard(lock);
        while(!end && next<count){
            // Wait only in a background worker, without a work-budget lease.
            // On an abandoned load the first woken worker retires the arena.
            if(parked){
                const auto until=handoffUntil;
                if(Clock::now()>=until){retired=stop();break;}
                space.wait_until(guard,until);
                continue;
            }
            const auto& m=scheduled(next).member;
            auto need=cost(m);
            if(entries[next].requested||need>cap||!m.packed||!m.bytes){++next;continue;}
            if((buf=make_space(need)))return next++;
            if(Clock::now()-activity>std::chrono::seconds(90)){retired=stop();break;}
            ++sleeping;
            space.wait_for(guard,std::chrono::seconds(2));
            --sleeping;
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
            if(end||parked)return false;
            if(train)plan.visit(pos->second);
            const auto i=size_t(plan.rank[pos->second]);
            auto& entry=entries[i];
            if(entry.requested)return false;
            entry.requested=true;
            activity=Clock::now();
            // A rare out-of-order request must not discard a whole window.
            if(i<next+128){
                latest=std::max(latest,i);
                // Keep out-of-order backend members while there is room.
                // make_space already reclaims old spans under pressure and
                // stop() drains everything, including an unused final tail.
                // Advance only past real requests. A single large lookup
                // must not skip yet-unrequested atlas or build members.
                while(next<count&&entries[next].requested)++next;
            }
            if(!entry.buffer){
                ++pending;
                if(sleeping)space.notify_all();
                return false;
            }
            buf=std::exchange(entry.buffer,nullptr);
        }
        const bool same=fl11::buffer::equal(packed,buf+m.bytes,m.packed);
        if(same)std::memcpy(output,buf,m.bytes);
        Arena retired;
        bool wake=false;
        {
            std::lock_guard guard(lock);
            retired=give(buf,cost(m));
            if(same){
                ++hits;bytes+=m.bytes;
                if(size_t(plan.rank[pos->second])<prefix)++primeHits;
            }else ++different;
            wake=sleeping!=0||(waitingTail&&live<=cap/12);
        }
        if(wake)space.notify_all();
        return same;
    }
    void adopt_prefix(){
        // Plan::restore validated a permutation. Preserve only an unbroken
        // prefix. Move pointers, never the source bytes or decoded data.
        std::array<Byte*,256> prior{};
        for(size_t i=0;i<prefix;++i)prior[i]=std::exchange(entries[i].buffer,nullptr);
        size_t n=0;
        while(n<prefix && plan.order[n]<prefix && prior[plan.order[n]]){
            entries[n].buffer=std::exchange(prior[plan.order[n]],nullptr);
            ++n;
        }
        for(size_t i=0;i<prefix;++i)if(prior[i])give(prior[i],cost(priority_for(build,i).member));
        next=prefix=n;
    }
    bool wanted(size_t i) const noexcept {
        return accepting.load(std::memory_order_relaxed)&&!entries[i].requested.load(std::memory_order_relaxed);
    }
    bool read(const Priority& p,Decoder& decoder,Byte* buf,const Item* job=nullptr){
        profile::prefetch(p.file);
        auto file=archives.get(source,p.file);
        // Place the larger decoded payload at the aligned arena base.
        if(!buf||!file->read(p.member,buf+p.member.bytes))return false;
        if(job && (job->requested.load(std::memory_order_relaxed)||!accepting.load(std::memory_order_relaxed)))return false;
        return decoder.decode(p.member,buf+p.member.bytes,buf);
    }
    // Called only by a retiring worker, after it released its work lease.
    // The unconsumed tail can be scattered throughout the animation arena.
    // Round free ranges IN, so even a one-byte reader keeps its whole page.
    static size_t return_empty_pages(Byte* base,const std::vector<Span>& spans) noexcept{
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        size_t unit=info.dwPageSize,total=0;
        if(!unit)return 0;
        for(const Span& span:spans){
            size_t start=(span.start+unit-1)/unit*unit;
            size_t stop=(span.start+span.length)/unit*unit;
            if(stop>start && VirtualFree(base+start,stop-start,MEM_DECOMMIT))
                total+=stop-start;
        }
        return total;
    }
    void finish(unsigned n=1,bool workerExit=false) noexcept{
        decltype(archives.slots) retired{};
        Arena released;
        std::unique_lock guard(lock);
        if(workerExit && working==1 && next==count && !parked && !end && arena && !tailOnly){
            if(live>cap/12){
                waitingTail=true;
                space.wait_for(guard,std::chrono::milliseconds(1100),
                    [&]{return end||parked||live<=cap/12;});
                waitingTail=false;
            }
            if(!end && !parked && next==count && arena){
                // Freeze the free list. stop() may retire entries and readers
                // may return their spans, but neither can mutate the list or
                // release the mapping until this worker reacquires the lock.
                tailOnly=returningPages=true;
                tailLive=live;
                auto* base=arena.get();
                guard.unlock();
                const auto freed=return_empty_pages(base,freeList);
                guard.lock();
                returnedBytes=freed;
                arena.get_deleter().size-=freed;
                if(freed)fl8::drop(fl8::Animation,freed);
                freeList.clear();
                returningPages=false;
                if(!live)released=std::move(arena);
            }
        }
        working-=n;
        if(!working)archives.drain(retired); // CloseHandle after guard destruction
    }
    void worker() noexcept{
        Decoder decoder;
        for(;;){
            Byte* buf=nullptr;
            size_t i=reserve(buf);
            if(i==count)break;
            bool ok=false;
            try{
                if(wanted(i)){
                    work::Lease lane(work::Kind::Animation,[&]() noexcept{return wanted(i);});
                    if(lane&&wanted(i))ok=read(scheduled(i),decoder,buf,&entries[i]);
                }
            }catch(...){}
            Arena retired;
            std::lock_guard guard(lock);
            if(ok)++decoded;
            else if(end||entries[i].requested){++skipped;skippedBytes+=scheduled(i).member.bytes;}
            else ++failed;
            if(end||entries[i].requested||!ok){
                retired=give(buf,cost(scheduled(i).member));
                if(sleeping)space.notify_all();
            }else entries[i].buffer=buf;
        }
        finish(1,true);
    }
};
std::atomic<Queue*> queue{nullptr};
unsigned window_mb(unsigned requested,uint64_t& ram){
    MEMORYSTATUSEX m{};m.dwLength=sizeof m;
    ram=GlobalMemoryStatusEx(&m)?m.ullAvailPhys/mib:0;
    return ram_budget::split(ram,requested,setting("LOADPROF_PREDECOMP",1),
                         setting("DSTFAST_DYNAMIC",1)).animation;
}
// Only the owner can publish a Queue to the renderer. The reader may fill
// a small prefix in the final arena before the native adapter is active.
// The handoff mutex is never held while reading or inflating data.
struct Staging {
    std::mutex guard;
    std::condition_variable changed;
    std::atomic<bool> sealed{false};
    std::atomic_flag preparing=ATOMIC_FLAG_INIT;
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
           " anim_cancelled="+std::to_string(q->skipped)+" anim_avoided_output="+std::to_string(q->skippedBytes)+
           " anim_mismatch="+std::to_string(q->different)+" anim_peak="+std::to_string(q->peak)+
           " anim_live="+std::to_string(q->live)+" anim_cap="+std::to_string(q->cap);
}

void launch(Queue* q,Log log){
    const unsigned total=q->workerLimit;
    {
        std::lock_guard guard(q->lock);
        if(q->end||q->working||!total)return;
        q->working=total; // reserve before a worker can finish or a VM can restart
    }
    for(unsigned i=0;i<total;++i){
        if(!q->accepting.load()){q->finish(total-i);break;}
        try{std::thread([q](){q->worker();}).detach();}
        catch(...){
            q->finish(total-i);
            if(log)log("Could not start an additional prefetch worker");
            break;
        }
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
    // Reserve an unpublished span in the final arena. prepare_stream may
    // seal and adopt the queue during I/O. In that case the reservation
    // stays charged and invisible until we return it under the queue lock.
    Decoder decoder;
    const auto limit=std::min<uint64_t>(uint64_t(chosen)*mib/8,12*mib);
    size_t used=0;
    for(size_t i=0;i<count&&i<256;++i){
        const auto& p=asset_at(i);
        if(!p.file)break;
        const auto n=Queue::cost(p.member);
        if(!n||used+n>limit||n>2*mib)break;
        work::Lease lane(work::Kind::Animation,[&]() noexcept{return !s.sealed.load();});
        if(!lane)return;
        Byte* dst=nullptr;
        {
            std::lock_guard lock(s.guard);
            if(s.sealed)return;
            dst=q->take(n);
        }
        if(!dst)break;
        bool ok=false;
        try{ok=q->read(p,decoder,dst);}catch(...){}
        Queue::Arena retired;
        std::lock_guard lock(s.guard);
        if(!ok||s.sealed){
            std::lock_guard live(q->lock);
            retired=q->give(dst,n);
            if(q->sleeping)q->space.notify_all();
            break;
        }
        q->primeBytes+=uint64_t(p.member.packed)+p.member.bytes;
        q->entries[i].buffer=dst;
        ++q->decoded;++q->primed;
        used+=n;
        q->prefix=q->next=i+1;
    }
}catch(...){}
void cancel_prime() noexcept{
    auto& s=staging();
    std::shared_ptr<Queue> retired;
    {
        std::lock_guard lock(s.guard);
        s.sealed=true;retired=std::move(s.candidate);s.changed.notify_all();
    }
    work::wake_cancelled();
}
// If a startup is abandoned after modmain, release the speculative window.
// This is called only from the background reader after all hints are sent.
void expire_prime() noexcept try{
    auto& s=staging();
    std::shared_ptr<Queue> retired;
    std::unique_lock lock(s.guard);
    if(s.candidate&&!s.changed.wait_for(lock,std::chrono::seconds(3),[&]{return s.sealed.load();})){
        s.sealed=true;retired=std::move(s.candidate);
        lock.unlock();work::wake_cancelled();
    }
}catch(...){cancel_prime();}
bool known_animation(std::string_view p){
    auto* q=queue.load();
    return q&&p.starts_with("anim/")&&q->paths.contains(p)&&q->animNotice.clean()&&q->dataNotice.clean();
}
void prepare_stream(const fs::path& data,Log log) {
    if(queue.load())return;
    auto& stage=staging();
    if(stage.preparing.test_and_set(std::memory_order_acquire))return;
    struct Unlock{std::atomic_flag& flag;~Unlock(){flag.clear(std::memory_order_release);}} release{stage.preparing};
    if(queue.load())return;
#ifdef DSTFAST_PROFILE
    {std::lock_guard lock(captureMutex);
    captureFile=_wfopen((data.parent_path()/L"bin64/animation-order.txt").c_str(),L"wb");}
#endif
    uint64_t ram=0;
    auto chosen=window_mb(setting("DSTFAST_RAM_MB",setting("LOADPROF_PRE_BUDGET_MB",256,512),512),ram);
    std::shared_ptr<Queue> candidate;
    {
        std::lock_guard guard(stage.guard);
        stage.sealed=true;
        candidate=std::move(stage.candidate);
        stage.changed.notify_all();
    }
    work::wake_cancelled();
    if(candidate&&(candidate->source!=data/L"anim"||candidate->cap!=uint64_t(chosen)*mib))candidate.reset();
    if(!candidate){
        candidate=std::make_shared<Queue>();
        candidate->source=data/L"anim";
        if(!candidate->initialize(uint64_t(chosen)*mib))chosen=0;
    }
    if(candidate->dataNotice.watch(data)&&candidate->animNotice.watch(candidate->source,false,true)){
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
        std::lock_guard guard(candidate->lock); // a sealed read may still be releasing a span
        candidate->adopt_prefix();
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
    log("animation staged=%llu adopted=%zu direct_bytes=%llu",q->primed,q->prefix,q->primeBytes);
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
    if(q&&q->accepting.load(std::memory_order_acquire)&&q->consume(m,data,out)){profile::decoded(m.bytes,true);return true;}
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
    const bool nextVm=!std::strcmp(stage,"next_vm")&&q->workerLimit;
    const bool closing=!std::strcmp(stage,"vm_close");
    MEMORYSTATUSEX status{};status.dwLength=sizeof status;
    const bool valid=(closing||nextVm)&&q->dataNotice.clean()&&q->animNotice.clean()&&
        GlobalMemoryStatusEx(&status)&&status.ullAvailPhys>q->cap+2048*mib;
    Queue::Arena retired;
    std::unique_lock guard(q->lock);
    const bool learned=!std::strcmp(stage,"assets")&&!q->end;
    const bool carried=nextVm&&valid&&q->adopt();
    if(closing&&valid&&!q->end&&q->working&&q->next<count&&!q->parked){
        q->park();
    }else if(learned||closing||(nextVm&&q->parked&&!carried)){
        retired=q->stop();
        if(learned&&q->train)q->plan.learn(memory.data);
    }
    const bool resumed=nextVm&&valid&&!retired&&q->end&&q->restart();
    const auto used=q->plan.used,changed=q->plan.changed,cycles=q->plan.cycles;
    const auto skipped=q->skipped,avoided=q->skippedBytes;
    const auto hits=q->hits,bytes=q->bytes,decoded=q->decoded,evicted=q->evicted;
    const auto pending=q->pending,peak=q->peak,live=q->live,different=q->different,failed=q->failed;
    const auto returned=q->returnedBytes,remaining=q->tailLive;
    const auto active=q->working;
    guard.unlock();
    retired.reset();
    if(resumed)launch(q,log);
    if(!log)return;
    if(learned)log("P11 animation returned=%zu tail=%zu",returned,remaining);
    if(learned)log("request order learned=%zu moved=%zu cycles=%zu archive_reuses=%llu",
                   used,changed,cycles,q->archives.hits.load());
    if(carried)log("RAM verified animation window carried across VM live=%llu active=%u",live,active);
    if(resumed)log("RAM prefetch resumed on VM transition");
    log("RAM cancellations=%llu avoided_output_bytes=%llu",skipped,avoided);
    log("RAM %s hits=%llu hit_bytes=%llu inline=%llu queued=%llu stale=%llu misses=%llu peak=%llu live=%llu active=%u mismatch=%llu pre_errors=%llu decode_errors=%llu",
        stage,hits,bytes,inlines.load(),decoded,evicted,pending,peak,live,
        active,different,failed,bad.load());
}
}
