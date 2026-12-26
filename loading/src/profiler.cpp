// Opt-in process metrics run on a Windows timer even between callbacks.
// Stack traces remain cooperative: never suspend a thread holding game locks.
#include "profiler.hpp"
#include "options.hpp"
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>

namespace dst768513::profile {
namespace {
namespace fs=std::filesystem;
constexpr uint64_t MiB=1ull<<20;
struct LastError {
    DWORD saved=GetLastError();
    ~LastError(){ SetLastError(saved); }
};
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    ~Handle(){ if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value); }
    Handle(const Handle&)=delete;
    explicit Handle(HANDLE h=INVALID_HANDLE_VALUE):value(h){}
};
struct Output {
    Handle file;
    uint64_t remaining=0;
    bool open(const fs::path& root,const wchar_t* name,uint64_t limit,const char* header=nullptr) {
        // A new file for this session. Do not follow, append to or truncate
        // an existing path supplied through the diagnostic directory.
        file.value=CreateFileW(win_path(root/name).c_str(),GENERIC_WRITE,
            FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file.value==INVALID_HANDLE_VALUE)return false;
        remaining=limit;
        if(header)write(header,std::strlen(header));
        return remaining!=0;
    }
    void write(const void* data,size_t size) noexcept {
        if(!remaining)return;
        DWORD done=0;
        if(size>remaining || !WriteFile(file.value,data,static_cast<DWORD>(size),&done,nullptr) ||
           done!=size){ remaining=0; return; }
        remaining-=size;
    }
    void line(const char* fmt,...) noexcept {
        if(!remaining)return;
        char buf[8192];
        va_list ap;
        va_start(ap,fmt);
        const int n=std::vsnprintf(buf,sizeof buf,fmt,ap);
        va_end(ap);
        if(n>0 && size_t(n)<sizeof buf)write(buf,size_t(n));
    }
};
uint64_t counter() noexcept {
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return uint64_t(t.QuadPart);
}
std::string utf8(const wchar_t* path) {
    if(!path)return {};
    auto text=fs::path(path).u8string();
    std::string result(text.begin(),text.end());
    for(char& c:result)if(c=='\n'||c=='\t'||c=='\r')c=' ';
    return result;
}
double rate() noexcept {
    char value[32]{};
    const DWORD n=GetEnvironmentVariableA("LOADPROF_SAMPLE",value,sizeof value);
    if(!n||n>=sizeof value)return 0;
    double hz=0;
    auto result=std::from_chars(value,value+n,hz);
    if(result.ec!=std::errc{}||result.ptr!=value+n||!std::isfinite(hz)||hz<0.01||hz>1000)return 0;
    return hz;
}
struct Record {
    double time;
    DWORD tid;
    uint16_t frames;
    uint8_t worker;
    uint8_t reserved;
    void* stack[64];
};
static_assert(offsetof(Record,stack)==16 && sizeof(Record)==528);
double millis(FILETIME ft) noexcept {
    return double((uint64_t(ft.dwHighDateTime)<<32) | ft.dwLowDateTime)/10000.;
}

struct Session {
    HostV2 mirror{};
    PTP_TIMER timer=nullptr;
    void start_timer() noexcept {
        if(!period)return;
        // The client can release its VM during a world change. Pin the code
        // of the callback before handing the timer to the process thread pool.
        HMODULE self=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&counter),&self))return;
        timer=CreateThreadpoolTimer(timed,this,nullptr);
        if(!timer)return;
        LARGE_INTEGER delay{};
        delay.QuadPart=-1000000;
        FILETIME due{};std::memcpy(&due,&delay,sizeof due);
        SetThreadpoolTimer(timer,&due,100,10);
        info.line("process_timer_ms=100\nsuspend_threads=0\n");
    }
    static void CALLBACK timed(PTP_CALLBACK_INSTANCE,void* context,PTP_TIMER) noexcept {
        auto& s=*static_cast<Session*>(context);
        std::unique_lock guard(s.lock,std::try_to_lock);
        if(!guard)return;
        auto now=counter();
        if(now>=s.nextStats.load())s.summary(now);
        if(now>=s.nextProcess){
            s.nextProcess=now+s.freq/12;
            s.show_process(double(now)/s.freq);
        }
    }
    void stop_timer() noexcept {
        if(!timer)return;
        SetThreadpoolTimer(timer,nullptr,0,0);
        WaitForThreadpoolTimerCallbacks(timer,TRUE);
        CloseThreadpoolTimer(timer);
        timer=nullptr;
    }
    Log forward=nullptr;
    std::mutex lock;
    Output native,stats,paths,trace,checks,samples,threads,process,modules,info;
    std::unordered_set<HMODULE> seenModules;
    std::unordered_set<std::string> seenArchives;
    std::atomic<DWORD> mainThread{GetCurrentThreadId()};
    uint64_t freq=0,origin=0,period=0,nextModules=0,nextProcess=0;
    std::atomic<uint64_t> nextStats{0};
    std::atomic<uint64_t> local{0},prefetched{0},fallbacks{0},failures{0},bytes{0};

    bool open(const fs::path& dir) {
        LARGE_INTEGER qpf{};
        if(!QueryPerformanceFrequency(&qpf)||qpf.QuadPart<=0)return false;
        freq=uint64_t(qpf.QuadPart);
        origin=counter();
        if(!native.open(dir,L"loadprof_native.log",4*MiB))return false;
        stats.open(dir,L"stats.tsv",MiB,
            "seconds\tworking_set\tprivate_bytes\tread_calls\tinline_n\tpre_hit_n\tfallback_n\tfail_n\toutput_bytes\n");
        paths.open(dir,L"prefetch_paths.txt",MiB);
        if(setting("LOADPROF_TRACE_REQUESTS",0))
            trace.open(dir,L"zip_requests.tsv",4*MiB,"crc32\tcompressed_size\tuncompressed_size\n");
        if(setting("LOADPROF_CHECK_LONG_PATH",0))
            checks.open(dir,L"long_path_check.log",MiB,"win_error\trequested\tactual\n");
        const double hz=rate();
        if(hz && samples.open(dir,L"samples.bin",16*MiB) &&
           threads.open(dir,L"threads.tsv",4*MiB,"t\ttid\tuser_ms\tkernel_ms\tmcycles\n") &&
           process.open(dir,L"proc.tsv",2*MiB,
            "t\tpage_faults\tworking_set\tprivate_bytes\tread_ops\tread_bytes\twrite_ops\twrite_bytes\tother_ops\tother_bytes\n") &&
           modules.open(dir,L"modules.tsv",MiB,"base\tsize\tpath\n") &&
           info.open(dir,L"sampler_info.txt",4096)) {
            period=std::max<uint64_t>(1,static_cast<uint64_t>(std::ceil(double(freq)/hz)));
            info.line("hz=%.6g\nqpc_frequency=%llu\nhigh_resolution_timer=0\nsampler_tid=0\n"
                      "start=%.6f\nmode=cooperative\nmain_tid=%lu\n",hz,freq,double(origin)/freq,mainThread.load());
        }
        native.line("0.000000 diagnostics enabled, sampling=%s\n",period?"cooperative":"off");
        return true;
    }
    void summary(uint64_t now) noexcept {
        nextStats.store(now+freq,std::memory_order_relaxed);
        PROCESS_MEMORY_COUNTERS_EX mem{};
        mem.cb=sizeof mem;
        if(!GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),
                                 sizeof mem))return;
        const auto a=local.load(),b=prefetched.load(),c=fallbacks.load();
        stats.line("%.6f\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
            double(now-origin)/freq,mem.WorkingSetSize,mem.PrivateUsage,a+b+c,a,b,c,failures.load(),bytes.load());
    }
    void show_modules() {
        if(!modules.remaining||seenModules.size()>=4096)return;
        HMODULE image[1024];
        DWORD needed=0;
        HANDLE self=GetCurrentProcess();
        if(!EnumProcessModules(self,image,sizeof image,&needed))return;
        const size_t count=std::min<size_t>(needed/sizeof(HMODULE),std::size(image));
        for(size_t i=0;i<count;++i){
            if(seenModules.contains(image[i]))continue;
            MODULEINFO m{};
            wchar_t path[2048];
            const auto n=GetModuleFileNameW(image[i],path,DWORD(std::size(path)));
            if(!n||n>=std::size(path)||!GetModuleInformation(self,image[i],&m,sizeof m))continue;
            seenModules.emplace(image[i]);
            modules.line("%llx\t%lx\t%s\n",reinterpret_cast<uintptr_t>(m.lpBaseOfDll),
                         m.SizeOfImage,utf8(path).c_str());
        }
    }
    void show_process(double time) noexcept {
        if(process.remaining){
            PROCESS_MEMORY_COUNTERS_EX mem{};
            mem.cb=sizeof mem;
            IO_COUNTERS io{};
            if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof mem)
               &&GetProcessIoCounters(GetCurrentProcess(),&io)){
                process.line("%.6f\t%lu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
                    time,mem.PageFaultCount,mem.WorkingSetSize,mem.PrivateUsage,io.ReadOperationCount,
                    io.ReadTransferCount,io.WriteOperationCount,io.WriteTransferCount,
                    io.OtherOperationCount,io.OtherTransferCount);
            }
        }
        if(!threads.remaining)return;
        const DWORD self=GetCurrentProcessId();
        Handle list(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0));
        if(list.value==INVALID_HANDLE_VALUE)return;
        THREADENTRY32 e{};
        e.dwSize=sizeof e;
        if(!Thread32First(list.value,&e))return;
        do {
            if(e.th32OwnerProcessID!=self)continue;
            Handle h(OpenThread(THREAD_QUERY_LIMITED_INFORMATION,FALSE,e.th32ThreadID));
            if(!h.value||GetProcessIdOfThread(h.value)!=self)continue;
            ULONG64 cycles=0;
            FILETIME born{},done{},kernel{},user{};
            if(QueryThreadCycleTime(h.value,&cycles)&&GetThreadTimes(h.value,&born,&done,&kernel,&user))
                threads.line("%.6f\t%lu\t%.3f\t%.3f\t%.3f\n",
                             time,e.th32ThreadID,millis(user),millis(kernel),cycles/1e6);
        }while(Thread32Next(list.value,&e));
    }
    void observe() {
        const auto now=counter();
        static thread_local uint64_t next=0;
        if((!period||now<next)&&now<nextStats.load(std::memory_order_relaxed))return;
        // Do not block a loading thread behind another thread's statistics.
        std::unique_lock guard(lock,std::try_to_lock);
        if(!guard)return;
        if(now>=nextStats.load(std::memory_order_relaxed))summary(now);
        if(!period||now<next)return;
        const auto tid=GetCurrentThreadId();
        const bool worker=tid!=mainThread.load(std::memory_order_relaxed);
        next=now+period*(worker?10u:1u);
        const double time=double(now)/freq;
        if(samples.remaining){
            Record sample{};
            sample.time=time;
            sample.tid=tid;
            sample.worker=worker;
            sample.frames=CaptureStackBackTrace(1,64,sample.stack,nullptr);
            if(sample.frames)samples.write(&sample,16+sizeof(void*)*sample.frames);
        }
        if(now>=nextModules){
            nextModules=now+freq/2;
            show_modules();
        }
        if(now>=nextProcess){
            nextProcess=now+freq/10;
            show_process(time);
        }
    }
    void archive(const char* name) {
        if(!name||!paths.remaining||seenArchives.size()>=16384||std::strpbrk(name,"\r\n\t"))return;
        if(seenArchives.emplace(name).second)paths.line("anim/%s\n",name);
    }
};
// Timer callbacks and this optional diagnostics session share process lifetime.
// The fixture drains its timer explicitly, never from CRT/DLL shutdown.
Session* session=nullptr;
std::mutex startup;
struct Vm {
    lua_State* owner=nullptr;
    Lua51 api{};
    Log log=nullptr;
};
thread_local Vm current;
void mirror_log(const char* fmt,...) {
    LastError preserve;
    auto& s=*session;
    char buf[8192]{};
    va_list ap;va_start(ap,fmt);
    const int n=std::vsnprintf(buf,sizeof buf,fmt,ap);
    va_end(ap);
    if(n<0)return;
    if(s.forward)s.forward("%s",buf);
    std::lock_guard guard(s.lock);
    const auto now=counter();
    s.native.line("%.6f %s\n",double(now-s.origin)/s.freq,buf);
    if(!std::strncmp(buf,"native ",7)||now>=s.nextStats.load(std::memory_order_relaxed))s.summary(now);
}
} // namespace

const HostV2* init(const HostV2* h) noexcept try {
    if(!h||!h->log||!setting("FL_LOADING_PROFILE",0))return h;
    LastError preserve;
    std::lock_guard guard(startup);
    if(session)return h->log==session->forward?&session->mirror:h;
    std::wstring out(32768,L'\0');
    const auto n=GetEnvironmentVariableW(L"LOADPROF_OUT",out.data(),DWORD(out.size()));
    if(!n||n>=out.size())return h;
    out.resize(n);
    auto root=fs::absolute(fs::path(out)).lexically_normal();
    fs::create_directories(root);
    // Keep old runs, including files that another client is still writing.
    if(!fs::is_empty(root)){
        root/=(L"run-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(counter()));
        if(!fs::create_directory(root))return h;
    }
    auto candidate=std::make_unique<Session>();
    if(!candidate->open(root))return h;
    candidate->forward=h->log;
    candidate->mirror=*h;
    candidate->mirror.log=mirror_log;
    session=candidate.release();
    session->start_timer();
    detail::enabled.store(true,std::memory_order_release);
    poll();
    return &session->mirror;
}catch(...){return h;}

void bind_vm(lua_State* L,const Lua51* api,Log log) noexcept {
    current={L,api?*api:Lua51{},log};
    if(active()){
        session->mainThread=GetCurrentThreadId();
        poll();
    }
}
void unbind_vm(lua_State* L) noexcept {
    if(current.owner==L)current={};
}
int tail_note(lua_State* L) noexcept {
    if(!L||current.owner!=L||!current.log||!current.api.tolstring||!current.api.gettop||
       current.api.gettop(L)<2)return 0;
    size_t n=0;
    auto p=current.api.tolstring(L,2,&n);
    if(p&&n==1&&(*p=='0'||*p=='1'||*p=='?'))
        current.log("LuaJIT jit.util.disabletailcall=%c",*p);
    return 0;
}

void detail::checkpoint() noexcept try {
    LastError preserve;
    session->observe();
}catch(...){}
void detail::count(uint32_t bytes,bool hit,bool failed,bool fallback) noexcept {
    auto& s=*session;
    if(failed){++s.failures;return;}
    if(fallback){++s.fallbacks;return;}
    if(hit)++s.prefetched;else ++s.local;
    s.bytes+=bytes;
}
void detail::archive(const char* name) noexcept try {
    LastError preserve;
    poll();
    std::lock_guard guard(session->lock);
    session->archive(name);
}catch(...){}
void request(const char* file,uint32_t crc,uint32_t packed,uint32_t bytes,uint32_t) noexcept try {
    if(!active())return;
    LastError preserve;
    std::lock_guard guard(session->lock);
    session->archive(file);
    session->trace.line("%08x\t%u\t%u\n",crc,packed,bytes);
}catch(...){}
void path_check(const wchar_t* requested,const wchar_t* actual,unsigned long error) noexcept try {
    if(!active())return;
    LastError preserve;
    std::lock_guard guard(session->lock);
    if(session->checks.remaining)
        session->checks.line("%lu\t%s\t%s\n",error,utf8(requested).c_str(),utf8(actual).c_str());
}catch(...){}
#ifdef DSTFAST_PROFILE_TEST
void reset_fixture() {
    detail::enabled=false;
    current={};
    if(session)session->stop_timer();
    delete session;session=nullptr;
}
#endif
} // namespace dst768513::profile
