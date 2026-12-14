/* Fixture only. Profile VM allocation sizes and Win32 heaps of the calling
   process. Counts only, no payloads, addresses, identities or call stacks. */
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <stdint.h>
extern IMAGE_DOS_HEADER __ImageBase;
typedef struct { ULONGLONG reserved,committed; DWORD prot,n; } Region;
static Region hist[10000];
static int nrows;

/* Lab-only: count resident pages within two observed private commit size
 * classes. Never read any page payload or write any address to the log.
 * Only requested in the unmeasured diagnostic tail. */
static unsigned shot;
static unsigned resident[2],counts[2],badquery;
static void census(void *start,ULONGLONG total, ULONGLONG live, DWORD prot){
 if(!start || shot!=6 || total!=live || prot!=4 ||
    (total!=4194304 && total!=33558528))return;
 int group=total==4194304?0:1;
 counts[group]++;
 PSAPI_WORKING_SET_EX_INFORMATION block[256];
 for(SIZE_T i=0;i<total/4096;){
    DWORD count=(DWORD)(total/4096-i);
    if(count>256)count=256;
    for(DWORD j=0;j<count;j++)block[j].VirtualAddress=(BYTE*)start+4096*(i+j);
    if(!QueryWorkingSetEx(GetCurrentProcess(),block,count*sizeof(*block))){++badquery;return;}
    for(DWORD j=0;j<count;j++)resident[group]+=block[j].VirtualAttributes.Valid;
    i+=count;
 }
}
static void add(ULONGLONG total, ULONGLONG live, DWORD prot) {
 if(!live)return;
 for(int i=0;i<nrows;++i){
    if(hist[i].reserved==total && hist[i].committed==live && hist[i].prot==prot){hist[i].n++;return;}
 }
 if(nrows<10000)hist[nrows++]=(Region){total,live,prot,1};
}
__declspec(dllexport) int count_memory(void *L){
 (void)L;
 wchar_t path[800];DWORD n=GetModuleFileNameW((HMODULE)&__ImageBase,path,740);
 if(!n||n>738)return 0;
 wcscpy(path+n,L".csv");
 FILE *fp=_wfopen(path,L"ab");
 if(!fp)return 0;
 PROCESS_MEMORY_COUNTERS_EX pm={0};
 GetProcessMemoryInfo(GetCurrentProcess(),(void*)&pm,sizeof(pm));
 fprintf(fp,"snap,%llu,%llu,%llu\n",GetTickCount64(),(ULONGLONG)pm.PrivateUsage,(ULONGLONG)pm.WorkingSetSize);
 wchar_t str[4];
 fprintf(fp,"scope,%d,%d\n",
     (int)(GetEnvironmentVariableW(L"DS_ALLOC_SHIM",str,4)>0),
     (int)(GetEnvironmentVariableW(L"FRAMELAB_CLIENT_WINHEAP",str,4)>0));
 fprintf(fp,"plugins,%d,%d\n",GetModuleHandleW(L"TracyClient.dll")!=NULL,GetModuleHandleW(L"plugin_debug_profiler.dll")!=NULL);
 nrows=0;
 MEMORY_BASIC_INFORMATION info;
 ULONGLONG total=0,live=0;
 void *cur=NULL;
 DWORD prot=0;
 for(uintptr_t a=0;VirtualQuery((void*)a,&info,sizeof(info))==sizeof(info);){
    if(info.AllocationBase!=cur){
       census(cur,total,live,prot);add(total,live,prot);cur=info.AllocationBase;total=live=0;prot=info.AllocationProtect;
    }
    if(info.Type==MEM_PRIVATE){
       total+=info.RegionSize;
       if(info.State==MEM_COMMIT)live+=info.RegionSize;
    }
    if(!info.RegionSize||a>UINTPTR_MAX-info.RegionSize)break;
    a+=info.RegionSize;
 }
 census(cur,total,live,prot);add(total,live,prot);
 if(shot==6)fprintf(fp,"resident,%u,%u,%u,%u,%u\n",counts[0],resident[0],counts[1],resident[1],badquery);
 for(int i=0;i<nrows;++i)fprintf(fp,"map,%llu,%llu,%lu,%lu\n",hist[i].reserved,hist[i].committed,(unsigned long)hist[i].prot,(unsigned long)hist[i].n);
 HANDLE heaps[256]; DWORD count=GetProcessHeaps(256,heaps);
 typedef struct {DWORD cb; SIZE_T cbAllocated,cbCommitted,cbReserved,cbMaxReserve;} Stats;
 typedef BOOL (WINAPI *hs_t)(HANDLE,DWORD,Stats*);
 hs_t hs=(hs_t)(uintptr_t)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"HeapSummary");
 if(hs && count<=256) for(DWORD i=0;i<count;i++){
    Stats st={0};st.cb=sizeof(st);
    if(hs(heaps[i],0,&st))fprintf(fp,"heap,%llu,%llu,%llu,%d\n",(ULONGLONG)st.cbAllocated,(ULONGLONG)st.cbCommitted,(ULONGLONG)st.cbReserved,heaps[i]==GetProcessHeap());
 }
 fclose(fp);return 0;
}

__declspec(dllexport) int census_later(void *L){shot=6;return count_memory(L);}
