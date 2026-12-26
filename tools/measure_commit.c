/* Build only as a dependency of the isolated controller. No game entry.
 * Sum committed bytes by reservation size. The controller only supplies a
 * query handle for the process it just created. No contents or addresses
 * are read out, written or included in the resulting aggregate. */
#include <windows.h>
#include <psapi.h>
#include <stdint.h>
#define M (1024ull*1024)
typedef struct Group { uint64_t blocks,reserved,committed,writable; } Group;
typedef struct Summary {
    uint64_t private_before,private_after,peak_private,peak_ws,pf,regions;
    Group buckets[14];
} Summary;
static unsigned kind(uint64_t n) {
    if(n<65536)return 0;
    if(n<M)return 1;
    if(n<2*M)return 2;
    if(n<4*M)return 3;
    if(n<8*M)return 4;
    if(n<16*M)return 5;
    if(n<32*M)return 6;
    if(n==32*M)return 7;
    if(n<64*M)return 8;
    if(n<128*M)return 9;
    if(n<256*M)return 10;
    return 11;
}
static void finish(Summary* t,DWORD type,uint64_t size,uint64_t used,uint64_t write){
    if(!size)return;
    unsigned i=type==MEM_PRIVATE?kind(size):type==MEM_MAPPED?12:13;
    Group* g=&t->buckets[i];
    ++g->blocks;g->reserved+=size;g->committed+=used;g->writable+=write;
}
__declspec(dllexport) int account(HANDLE child,Summary* t){
    PROCESS_MEMORY_COUNTERS_EX m={0};
    m.cb=sizeof m;
    if(!child || !t || !K32GetProcessMemoryInfo(child,(PROCESS_MEMORY_COUNTERS*)&m,sizeof m))return 0;
    *t=(Summary){0};
    t->private_before=m.PrivateUsage;
    uintptr_t cursor=0;
    void* base=NULL;
    MEMORY_BASIC_INFORMATION r;
    uint64_t size=0,used=0,write=0;
    DWORD type=0;
    while(VirtualQueryEx(child,(void*)cursor,&r,sizeof(r))==sizeof(r)){
        uintptr_t next=(uintptr_t)r.BaseAddress+r.RegionSize;
        if(next<=cursor||++t->regions>200000)return 0;
        cursor=next;
        if(base!=r.AllocationBase){
            finish(t,type,size,used,write);
            size=used=write=0;type=r.Type;base=r.AllocationBase;
        }
        if(!base || r.State==MEM_FREE)continue;
        size+=r.RegionSize;
        if(r.State==MEM_COMMIT){
            used+=r.RegionSize;
            if(r.Protect&(PAGE_READWRITE|PAGE_EXECUTE_READWRITE))write+=r.RegionSize;
        }
    }
    if(GetLastError()!=ERROR_INVALID_PARAMETER || !t->regions)return 0;
    finish(t,type,size,used,write);
    if(!K32GetProcessMemoryInfo(child,(PROCESS_MEMORY_COUNTERS*)&m,sizeof m))return 0;
    t->private_after=m.PrivateUsage;t->peak_private=m.PeakPagefileUsage;
    t->peak_ws=m.PeakWorkingSetSize;t->pf=m.PageFaultCount;
    return 1;
}
