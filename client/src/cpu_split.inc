/* Windows only. Called on the owning game VM, never in DllMain, a renderer
   callback or a worker. No process enumeration, injection or remote writes.
   Local events live in this logon session. A client offers its own player
   in this world; the server acknowledges only after applying its own mask. */
#include "cpu_topology.h"

enum {
    FL_CPU_IDLE=0, FL_CPU_WAIT=1, FL_CPU_ACTIVE=2,
    FL_CPU_UNSUPPORTED=-1, FL_CPU_RESTRICTED=-2, FL_CPU_CHANGED=-3,
    FL_CPU_SYSTEM=-4, FL_CPU_BUSY=-5, FL_CPU_INPUT=-6, FL_CPU_RESTORE=-7
};
typedef BOOL (WINAPI *FlCpuDefaults)(HANDLE, PULONG, ULONG, PULONG);
typedef struct {
    FlCpuPlan plan;
    FlCpuDefaults defaults;
    HANDLE beacon;
    uint64_t session, applied;
    int disabled;
} FlCpuSplit;
static FlCpuSplit fl_cpu;

static bool fl_cpu_topology(uint64_t all, FlCpuPlan *plan) {
    if (GetActiveProcessorGroupCount()!=1) return false;
    DWORD bytes=0;
    if (GetLogicalProcessorInformationEx(RelationProcessorCore,NULL,&bytes) ||
        GetLastError()!=ERROR_INSUFFICIENT_BUFFER || !bytes || bytes>65536) return false;
    unsigned char *buf=malloc(bytes);
    if (!buf) return false;
    FlCpuCore cores[64];
    size_t n=0, pos=0;
    DWORD size=bytes;
    const size_t minimum=offsetof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX,Processor)
                       +offsetof(PROCESSOR_RELATIONSHIP,GroupMask)+sizeof(GROUP_AFFINITY);
    bool ok=GetLogicalProcessorInformationEx(RelationProcessorCore,(void *)buf,&size) && size<=bytes;
    while (ok && pos<size) {
        if (n>=64 || size-pos<minimum || pos%sizeof(void *)) { ok=false; break; }
        const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *row=(const void *)(buf+pos);
        if (row->Relationship!=RelationProcessorCore || row->Size<minimum || row->Size>size-pos ||
            row->Processor.GroupCount!=1 || row->Processor.GroupMask[0].Group) {
            ok=false;
            break;
        }
        cores[n++]=(FlCpuCore){row->Processor.GroupMask[0].Mask,row->Processor.EfficiencyClass};
        pos+=row->Size;
    }
    free(buf);
    return ok && pos==size && fl_cpu_plan(cores,n,all,plan);
}

/* A lookup tag, not authentication. The raw world and user strings never
   leave the calling process here. Version the names to avoid mixed plans. */
static uint64_t fl_cpu_tag(const char *world, size_t nw, const char *player, size_t np) {
    if (!world || !player || nw<8 || nw>128 || !np || np>128) return 0;
    uint64_t h=UINT64_C(14695981039346656037);
    const uint64_t step=UINT64_C(1099511628211);
    h=(h^nw)*step;
    for (size_t i=0;i<nw;i++) h=(h^(unsigned char)world[i])*step;
    h=(h^np)*step;
    for (size_t i=0;i<np;i++) h=(h^(unsigned char)player[i])*step;
    return h;
}
static void fl_cpu_name(wchar_t name[64], bool client, uint64_t key) {
    const wchar_t stem[]=L"Local\\FrameLab.CpuSplit.1.";
    const size_t n=sizeof(stem)/sizeof(stem[0])-1;
    memcpy(name,stem,sizeof(stem));
    name[n]=client ? L'C' : L'S';
    for (unsigned i=0;i<16;++i) name[n+1+i]=L"0123456789abcdef"[(key>>(4*i))&15];
    name[n+17]=0;
}
static bool fl_cpu_peer(bool client, uint64_t key) {
    wchar_t name[64];
    fl_cpu_name(name,!client,key);
    HANDLE peer=OpenEventW(SYNCHRONIZE,FALSE,name);
    if (!peer) return false;
    bool ready=WaitForSingleObject(peer,0)==WAIT_OBJECT_0;
    CloseHandle(peer); /* Never hold a peer alive across game ticks. */
    return ready;
}
static void fl_cpu_hide(void) {
    if (fl_cpu.beacon) {
        ResetEvent(fl_cpu.beacon);
        CloseHandle(fl_cpu.beacon);
        fl_cpu.beacon=NULL;
    }
    fl_cpu.session=0;
}
static int fl_cpu_publish(bool client, uint64_t key) {
    if (fl_cpu.beacon) return 0;
    wchar_t name[64];
    fl_cpu_name(name,client,key);
    SetLastError(0);
    HANDLE h=CreateEventW(NULL,TRUE,TRUE,name);
    if (!h) return FL_CPU_SYSTEM;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return FL_CPU_BUSY;
    }
    fl_cpu.beacon=h;
    fl_cpu.session=key;
    return 0;
}
static int fl_cpu_unapply(void) {
    if (!fl_cpu.applied) return 0;
    DWORD_PTR cur=0, sys=0;
    if (!GetProcessAffinityMask(GetCurrentProcess(),&cur,&sys)) return FL_CPU_RESTORE;
    if (cur!=fl_cpu.applied) {
        fl_cpu.applied=0; /* An external change takes precedence, even a full mask. */
        return FL_CPU_CHANGED;
    }
    if (sys!=fl_cpu.plan.all ||
        !SetProcessAffinityMask(GetCurrentProcess(),(DWORD_PTR)fl_cpu.plan.all)) return FL_CPU_RESTORE;
    fl_cpu.applied=0;
    return 0;
}
static int fl_cpu_leave(int reason) {
    fl_cpu_hide();
    int recovery=fl_cpu_unapply();
    if (recovery<0) reason=recovery;
    if (reason<0) fl_cpu.disabled=reason;
    return fl_cpu.disabled ? fl_cpu.disabled : reason;
}
static void fl_cpu_close(void) {
    fl_cpu_leave(FL_CPU_IDLE);
    if (!fl_cpu.applied) memset(&fl_cpu,0,sizeof(fl_cpu));
}
static int fl_cpu_check(void) {
    DWORD_PTR cur=0, sys=0;
    if (!GetProcessAffinityMask(GetCurrentProcess(),&cur,&sys)) return FL_CPU_SYSTEM;
    if (!fl_cpu.plan.all) {
        if (cur!=sys) return FL_CPU_RESTRICTED;
        if (!fl_cpu_topology(sys,&fl_cpu.plan)) return FL_CPU_UNSUPPORTED;
        HMODULE k=GetModuleHandleW(L"kernel32.dll");
        if (!k) return FL_CPU_SYSTEM;
        fl_cpu.defaults=(FlCpuDefaults)(void *)GetProcAddress(k,"GetProcessDefaultCpuSets");
    }
    if (fl_cpu.plan.all!=sys) return FL_CPU_UNSUPPORTED;
    if (fl_cpu.applied && cur!=fl_cpu.applied) return FL_CPU_CHANGED;
    if (!fl_cpu.applied && cur!=sys) return FL_CPU_RESTRICTED;
    ULONG sets=0;
    if (fl_cpu.defaults && (!fl_cpu.defaults(GetCurrentProcess(),NULL,0,&sets) || sets)) return FL_CPU_RESTRICTED;
    return 0;
}

static int fl_cpu_tick(bool client, uint64_t key) {
    if (fl_cpu.disabled) return fl_cpu_leave(fl_cpu.disabled);
    if (!key) return fl_cpu_leave(FL_CPU_IDLE);
    if (fl_cpu.session && fl_cpu.session!=key) {
        int done=fl_cpu_leave(FL_CPU_IDLE);
        if (done<0) return done;
    }
    int result=fl_cpu_check();
    if (result<0) return fl_cpu_leave(result);
    if (client) {
        result=fl_cpu_publish(true,key);
        if (result<0) return fl_cpu_leave(result);
    }
    if (!fl_cpu_peer(client,key)) {
        if (!client) return fl_cpu_leave(FL_CPU_WAIT);
        /* While waiting, keep only the client's opt-in marker. */
        result=fl_cpu_unapply();
        return result<0 ? fl_cpu_leave(result) : FL_CPU_WAIT;
    }
    if (!fl_cpu.applied) {
        uint64_t want=client ? fl_cpu.plan.client : fl_cpu.plan.server;
        if (!SetProcessAffinityMask(GetCurrentProcess(),(DWORD_PTR)want)) return fl_cpu_leave(FL_CPU_SYSTEM);
        fl_cpu.applied=want;
        result=fl_cpu_check();
        if (result<0) return fl_cpu_leave(result);
    }
    if (!client) {
        result=fl_cpu_publish(false,key);
        if (result<0) return fl_cpu_leave(result);
    }
    return FL_CPU_ACTIVE;
}
