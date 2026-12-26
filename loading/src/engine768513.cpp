#include "../../profiles/loader.hpp"
// Asset paths specific to the Windows x64 Klei runtime. Called only after
// the input component has validated this client and both companion builds.
#include "stream.hpp"
#include "segments.hpp"
#include "texture_pool.hpp"
#include "packed_window.hpp"
#include "diagnostics.hpp"
#include "profiler.hpp"
#include "long_names.hpp"
#include "session.hpp"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstring>
#include <memory>
#include <chrono>
#include <mutex>

namespace dst768513 {
namespace {
using U32=uint32_t;
using Byte=unsigned char;
struct EntryReader {
    Byte* block;
    Byte* nextIn;
    U32 availIn,totalIn;
    Byte* nextOut;
    U32 availOut,totalOut;
    Byte inflater[0x60-0x28];
    U32 offset;
    Byte extra[0x10];
    U32 runningCRC,expectedCRC,inLeft,outLeft;
    Byte alignment[0x98-0x84];
    U32 (*read)(void*,void*,Byte*,U32);
    Byte fileOps[0x10];
    int (*seek)(void*,void*,U32,int);
    Byte closeOps[0x10];
    void *context,*file;
    U32 method,base,raw;
};
static_assert(offsetof(EntryReader,totalOut)==0x24 && offsetof(EntryReader,expectedCRC)==0x78);
static_assert(offsetof(EntryReader,read)==0x98 && offsetof(EntryReader,seek)==0xb0 && offsetof(EntryReader,raw)==0xe0);
struct GameZip { Byte header[0xc8]; EntryReader* current; };
struct SoundQueue { void* mixer; Byte fields[0x78]; volatile LONG pending; };
struct Bytes {void* owner; Byte *first,*last,*end;};
using ReadMember=int(*)(GameZip*,Byte*,U32);
using SoundTick=void(*)(SoundQueue*);
using Grow=void(*)(Bytes*,Byte*,size_t,const Byte*);
ReadMember readMember=nullptr;
SoundTick soundTick=nullptr;
Grow grow=nullptr;
Byte* (*allocate)(Bytes*,size_t)=nullptr;
void (*discard)(Bytes*,Byte*,size_t)=nullptr;
Byte* image=nullptr;
Log logger=nullptr;
std::atomic<uint64_t> fast{0},fallback{0},output{0},fills{0},filledBytes{0},audio{0},discarded{0};
std::atomic<SoundQueue*> lastSound{nullptr};

std::atomic<uint64_t> io_ns{0},inflate_ns{0},fill_ns{0};
using Timer=std::chrono::steady_clock;
uint64_t ns(Timer::time_point t){return std::chrono::duration_cast<std::chrono::nanoseconds>(Timer::now()-t).count();}
segments::Counts pieces;
PackedWindow inputs;
bool segmented=false,detailedTiming=false;
bool try_read(EntryReader& z,Byte* out,U32 n) noexcept {
    if(!out||!z.block||!n||n>96u*1024*1024||z.raw||z.availIn||z.totalOut||n!=z.outLeft||
       !z.read||!z.seek||!z.inLeft||z.inLeft>64u*1024*1024||z.method!=8)return false;
    const uint64_t off=uint64_t(z.base)+z.offset;
    if(off+z.inLeft>UINT32_MAX)return false;
    // Fetch through this specific open game stream. ZIP entries with the
    // same CRC but different compressed payloads must never be confused.
    auto start=detailedTiming?Timer::now():Timer::time_point{};
    PackedWindow::Input packed(inputs,z.inLeft);
    auto data=packed.get();
    if(!data||z.seek(z.context,z.file,U32(off),0)||
       z.read(z.context,z.file,data,z.inLeft)!=z.inLeft)return false;
    if(detailedTiming){io_ns+=ns(start);start=Timer::now();}
    const Member m{z.expectedCRC,z.inLeft,n,U32(off)};
    if(!decode_member(m,data,out))return false;
    if(detailedTiming)inflate_ns+=ns(start);
    z.offset+=m.packed;
    z.runningCRC=m.crc;
    z.outLeft=z.inLeft=0;
    z.totalOut=n;
    z.nextOut=out+n;z.availOut=0;
    return true;
}
int game_read(GameZip* zip,Byte* out,U32 n){
    profile::poll();
    if(zip&&zip->current&&out&&n){
        auto& z=*zip->current;
        const auto take=std::min(n,z.outLeft);
        int got=-1;
        if(try_read(z,out,take))got=int(take);
        else if(segmented)got=segments::stored(z,out,n,pieces);
        if(got>0){
        output+=unsigned(got);
        if((++fast%4096)==0)stream_report("read");
        return got;
        }
        if(segmented&&z.method==8&&n>=32768&&z.inLeft>=32768&&
           (n<z.outLeft||z.totalOut)&&!z.raw)
            return segments::deflate(z,out,n,pieces,[&](){return readMember(zip,out,n);});
    }
    profile::fallback();
    ++fallback;
    return readMember(zip,out,n);
}
void update_audio(SoundQueue* q) {
    profile::poll();
    if(q&&q!=lastSound.exchange(q)){
        const LONG pending=InterlockedCompareExchange(&q->pending,0,0);
        if(pending>1000 && InterlockedCompareExchange(&q->pending,0,pending)==pending)
            discarded+=static_cast<unsigned long>(pending);
    }
    ++audio;
    soundTick(q);
}
// Large texture scratch vectors use the game's own byte allocator. Only
// allocations obtained here may be retained, with their exact capacities.
// C++ containers outside this exact game build are never routed here.
using FreeBytes=void(*)(Bytes*,Byte*,size_t);
TexturePool pool;
std::atomic<bool> paired{false},loading{true};
std::atomic<ULONGLONG> refreshAt{};
void adjust_pool(bool force=false){
    if(!paired)return;
    const auto now=GetTickCount64();
    auto prev=refreshAt.load();
    if(!force&&(now<prev||!refreshAt.compare_exchange_strong(prev,now+750)))return;
    MEMORYSTATUSEX m{};m.dwLength=sizeof m;
    const auto limit=loading&&GlobalMemoryStatusEx(&m)?TexturePool::available(m.ullAvailPhys):0;
    pool.trim(limit,[](Byte* p,size_t n){Bytes owner{};discard(&owner,p,n);});
}
void release_bytes(Bytes* v,Byte* ptr,size_t n){
    if(!pool.release(ptr,n))discard(v,ptr,n);
}
Byte* get_scratch(Bytes* v,size_t& capacity){
    if(loading)adjust_pool();
    return pool.acquire(capacity,[&](size_t n){return allocate(v,n);});
}
// Redirect just the verified client's import. The DLL keeps its own system
// import, including for comparison mode; defer to existing third-party hooks.
bool install_long_names(const std::filesystem::path& data){
    auto slot=reinterpret_cast<void* volatile*>(image+flprofile::loader().long_paths);
    auto expected=reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetLongPathNameA"));
    auto callback=reinterpret_cast<void*>(&game_long_name);
    MEMORY_BASIC_INFORMATION page{};
    auto addr=image+flprofile::loader().long_paths;
    if(!expected||!VirtualQuery(addr,&page,sizeof(page))||page.Type!=MEM_IMAGE||
       page.AllocationBase!=image||(page.Protect!=PAGE_READONLY&&page.Protect!=PAGE_READWRITE)||
       *slot!=expected||!prepare_long_names(data))return false;
    DWORD saved=0,unused=0;
    if(!VirtualProtect(addr,sizeof(void*),PAGE_READWRITE,&saved))return false;
    const bool changed=InterlockedCompareExchangePointer(slot,callback,expected)==expected;
    if(!VirtualProtect(addr,sizeof(void*),saved,&unused)){
        if(changed)InterlockedCompareExchangePointer(slot,expected,callback);
        VirtualProtect(addr,sizeof(void*),saved,&unused);
        return false;
    }
    return changed;
}
bool texture_reuse(){
    MEMORYSTATUSEX mem{};mem.dwLength=sizeof mem;
    if(!GlobalMemoryStatusEx(&mem)||mem.ullAvailPhys<2048ull*1024*1024)return false;
    // The sole game-owned byte vector allocator pair for client 768513.
    HMODULE crt=GetModuleHandleW(L"MSVCP90.dll");
    if(!crt||reinterpret_cast<void*>(discard)!=reinterpret_cast<void*>(GetProcAddress(crt,"?deallocate@?$allocator@D@std@@QEAAXPEAD_K@Z"))||
        reinterpret_cast<void*>(allocate)!=reinterpret_cast<void*>(GetProcAddress(crt,"?allocate@?$allocator@D@std@@QEAAPEAD_K@Z")))return false;
    auto releaseSlot=reinterpret_cast<FreeBytes*>(image+flprofile::loader().discard);
    DWORD previous=0,ignored=0;
    if(!VirtualProtect(releaseSlot,sizeof(FreeBytes),PAGE_READWRITE,&previous))return false;
    *releaseSlot=release_bytes;
    if(!VirtualProtect(releaseSlot,sizeof(FreeBytes),previous,&ignored)){
        *releaseSlot=discard;
        VirtualProtect(releaseSlot,sizeof(FreeBytes),previous,&ignored);
        return false;
    }
    paired=true;adjust_pool(true);
    return true;
}
// Preserve the game's allocator, sizing policy and initialized bytes. Only
// the three asset-vector append sites use the bulk copy and fill path.
void append_bytes(Bytes* v,Byte* at,size_t n,const Byte* item){
    profile::poll();
    const void* caller=__builtin_return_address(0);
    if((caller!=image+flprofile::loader().fill_a && caller!=image+flprofile::loader().fill_b && caller!=image+flprofile::loader().fill_c)||!v||!item||at!=v->last||
       n<256||n>(96u<<20)||v->last<v->first||v->end<v->last){
        grow(v,at,n,item);return;
    }
    const size_t used=v->first?size_t(v->last-v->first):0;
    const size_t reserved=v->first?size_t(v->end-v->first):0;
    if(reserved>(128u<<20)){grow(v,at,n,item);return;}
    auto start=detailedTiming?Timer::now():Timer::time_point{};
    const Byte pad=*item;
    if(used+n>reserved){
        size_t next=std::max(used+n,reserved+reserved/2);
        auto fresh=get_scratch(v,next);
        if(!fresh){grow(v,at,n,item);return;}
        if(used)std::memcpy(fresh,v->first,used);
        if(v->first)release_bytes(v,v->first,reserved);
        v->first=fresh;v->end=fresh+next;
    }
    std::memset(v->first+used,pad,n);
    v->last=v->first+used+n;
    if(detailedTiming)fill_ns+=ns(start);
    filledBytes+=n;++fills;
}
} // namespace
void stream_report(const char* stage) noexcept{
    if(!logger)return;
    if(!std::strcmp(stage,"vm_close")){
        // Aborted loads may miss the normal end-of-assets notification.
        // Do not call host diagnostics while its Lua state is closing.
        if(loading.exchange(false)){
            inputs.loading(false);adjust_pool(true);
        }
        stream_stats(nullptr,stage);
        return;
    }
    if(detailedTiming)logger("ms zip_src=%.2f inflate_copy=%.2f vector=%.2f",io_ns.load()/1e6,inflate_ns.load()/1e6,fill_ns.load()/1e6);
    logger("native %s zip=%llu bytes=%llu default=%llu fills=%llu fill_bytes=%llu sound=%llu backlog=%llu",
           stage,fast.load(),output.load(),fallback.load(),fills.load(),filledBytes.load(),audio.load(),discarded.load());
    if(!std::strcmp(stage,"assets")){loading=false;inputs.loading(false);adjust_pool(true);}
    if(!std::strcmp(stage,"next_vm")){loading=true;inputs.loading(true);adjust_pool(true);}
    const auto in=inputs.stats();
    logger("packed hits=%llu reused_bytes=%llu alloc=%llu peak=%llu retained=%llu",
        in.hits,in.reused,in.allocations,in.peak,in.retained);
    logger("segments stored=%llu deflate=%llu bytes=%llu pushback=%llu retry=%llu",pieces.stored.load(),
        pieces.deflate.load(),pieces.bytes.load(),pieces.rewound.load(),pieces.failed.load());
    logger("P4 scratch compact_hits=%llu timing=%d",pool.smallHits.load(),int(detailedTiming));
    logger("scratch hits=%llu blocks=%llu bytes=%llu cap=%llu peak=%llu trimmed=%llu spill=%llu",
        pool.hits.load(),pool.retained.load(),pool.bytes(),pool.cap(),pool.peak.load(),pool.trimmed.load(),pool.overflow.load());
    if(auto s=long_names::state.load())
        logger("long name hits=%llu checks=%llu mismatches=%llu repairs=%llu",
            s->hits.load(),s->checks.load(),s->mismatches.load(),s->repairs.load());
    stream_stats(logger,stage);
    shader_stats(logger);
}
void start_resources(const std::filesystem::path& data,Log log) {
    if(!fl_current_build())return;
    if(!log||logger||!GetModuleHandleW(L"dontstarve_steam_x64.exe"))return;
    image=reinterpret_cast<Byte*>(GetModuleHandleW(nullptr));
    if(image!=reinterpret_cast<Byte*>(GetModuleHandleW(L"dontstarve_steam_x64.exe")))return;
    if(!std::filesystem::is_directory(data/"anim"))return;
    // The signed-off host is the only caller. Do not combine with a different
    // build or an existing replacement of these game functions.
    const bool zipOk=!std::memcmp(image+flprofile::loader().zip_read,"\x40\x56\x48\x83\xec\x20",6);
    const bool soundOk=!std::memcmp(image+flprofile::loader().audio_update,"\x40\x53\x48\x83\xec\x20",6);
    const bool fillOk=!std::memcmp(image+flprofile::loader().append,"\x48\x89\x54\x24\x10",5);
    if(!zipOk||!soundOk||!fillOk)
        log("preserving modified asset handlers: compatible zip=%d sound=%d fill=%d",int(zipOk),int(soundOk),int(fillOk));
    logger=log;
    if(MH_Initialize()!=MH_OK){log("Game asset adapter unavailable");return;}
    allocate=*reinterpret_cast<decltype(allocate)*>(image+flprofile::loader().allocate);
    discard=*reinterpret_cast<decltype(discard)*>(image+flprofile::loader().discard);
    detailedTiming=profile::active()||setting("FRAMELAB_TRACE_BOOT",0)!=0||setting("LOADPROF_TRACE_REQUESTS",0)!=0;
    segmented=setting("DSTFAST_SEGMENTS",1)!=0;
    const bool zip=zipOk&&setting("LOADPROF_INFLATE",1)&&MH_CreateHook(image+flprofile::loader().zip_read,reinterpret_cast<void*>(game_read),
                              reinterpret_cast<void**>(&readMember))==MH_OK;
    const bool fill=fillOk&&allocate&&discard&&setting("LOADPROF_FASTFILL",1)&&MH_CreateHook(image+flprofile::loader().append,reinterpret_cast<void*>(append_bytes),
                              reinterpret_cast<void**>(&grow))==MH_OK;
    const bool sound=soundOk&&setting("LOADPROF_AUDIO",1)&&MH_CreateHook(image+flprofile::loader().audio_update,reinterpret_cast<void*>(update_audio),
                              reinterpret_cast<void**>(&soundTick))==MH_OK;
    log("session shared memory=%d",int(memory.open()));
    const bool shader=prepare_shaders(log);
    if((!zip&&!fill&&!sound&&!shader)||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){log("Game resource startup failed");return;}
    log("%d asset adapter zip=%d fill=%d sound=%d shader=%d",fl_current_build(),int(zip),int(fill),int(sound),int(shader));
    const bool paths=install_long_names(data);
    const bool scratch=fill&&!setting("LOADPROF_NO_VECTOR_POOL",0)&&texture_reuse();
    log("long name adapter=%d",int(paths));
    log("texture scratch reuse=%d",int(scratch));
    diagnostics::features=unsigned(zip)|(unsigned(fill)<<1)|(unsigned(sound)<<2)|(unsigned(shader)<<3)|
        (unsigned(paths)<<4)|(unsigned(scratch)<<5)|(unsigned(zip&&segmented)<<6);
    diagnostics::streams=+[](){
        return " zip_hits="+std::to_string(fast.load())+" stock_reads="+std::to_string(fallback.load())+
            " stored_segments="+std::to_string(pieces.stored.load())+" compressed_segments="+std::to_string(pieces.deflate.load())+
            " segment_retries="+std::to_string(pieces.failed.load())+" texture_reuse="+std::to_string(pool.hits.load())+
            " texture_retained="+std::to_string(pool.bytes())+" texture_peak="+std::to_string(pool.peak.load());
    };
    if(zip)prepare_stream(data,log);
}
}
