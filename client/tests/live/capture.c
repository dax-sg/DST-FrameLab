/* Test tool. PID-scoped D3D9 timing events from a single private DST client.
 * No global kernel flags, no desktop capture, no module in any other process. */
#define UNICODE 1
#define _UNICODE 1
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <evntprov.h>
#include <evntrace.h>
#include <evntcons.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <wchar.h>
#ifndef EVENT_FILTER_TYPE_PID
#define EVENT_FILTER_TYPE_PID 0x80000004u
#endif
static const GUID d3d9={0x783aca0a,0x790e,0x4d7f,{0x84,0x51,0xaa,0x85,0x05,0x11,0xc6,0xb9}};
static DWORD pid;
static TRACEHANDLE reader;
static unsigned seen,other;
static uint64_t first_chain;
static VOID WINAPI collect(EVENT_RECORD *r) {
 const EVENT_HEADER *h=&r->EventHeader;
 if(memcmp(&h->ProviderId,&d3d9,sizeof(d3d9)))return;
 if(h->ProcessId!=pid){other++;return;}
 WORD id=h->EventDescriptor.Id;
 unsigned value=0,sync=0;
 if(id==1 && r->UserDataLength>=12) {
   uint64_t chain;memcpy(&chain,r->UserData,8);
   if(!first_chain)first_chain=chain;
   memcpy(&value,(const BYTE*)r->UserData+8,4);
   sync=0;
   ++seen;
   if(chain!=first_chain) value|=0x80000000u;
 }else if(id==2 && r->UserDataLength>=4){
   memcpy(&value,r->UserData,4);
 }else return;
 printf("%lld,%u,%lu,%u,%u\n",(long long)h->TimeStamp.QuadPart,(unsigned)id,h->ThreadId,value,sync);
}
static DWORD WINAPI consume(void *arg) {
 (void)arg;return ProcessTrace(&reader,1,NULL,NULL);
}
int wmain(int argc,wchar_t **argv) {
 if(argc!=2)return 1;
 pid=wcstoul(argv[1],NULL,10);
 if(!pid)return 1;
 HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
 WCHAR path[2048]={0}; DWORD n=2047;
 if(!proc||!QueryFullProcessImageNameW(proc,0,path,&n)||
    wcsstr(path,L"C:\\FrameLabTests\\one\\")!=path||
    !wcsrchr(path,L'\\')||_wcsicmp(wcsrchr(path,L'\\')+1,L"dontstarve_steam_x64.exe"))return 2;
 WCHAR key[100]={0};
 swprintf(key,100,L"FLClientRender_%lu_%lu",pid,GetCurrentProcessId());
 struct { EVENT_TRACE_PROPERTIES p; WCHAR title[128]; } st;
 memset(&st,0,sizeof(st));
 EVENT_TRACE_PROPERTIES *p=&st.p;
 p->Wnode.BufferSize=sizeof(st);
 p->Wnode.Flags=WNODE_FLAG_TRACED_GUID;
 p->Wnode.ClientContext=1;
 p->LogFileMode=EVENT_TRACE_REAL_TIME_MODE;
 p->BufferSize=32;p->MinimumBuffers=4;p->MaximumBuffers=32;p->FlushTimer=1;
 p->LoggerNameOffset=sizeof(*p);
 LARGE_INTEGER freq; QueryPerformanceFrequency(&freq);
 TRACEHANDLE session=0;
 DWORD rv=StartTraceW(&session,key,p);
 if(rv!=ERROR_SUCCESS){fprintf(stderr,"start %lu\n",rv);CloseHandle(proc);return 3;}
 EVENT_FILTER_DESCRIPTOR desc={0};desc.Ptr=(ULONGLONG)(uintptr_t)&pid;desc.Size=sizeof(pid);desc.Type=EVENT_FILTER_TYPE_PID;
 ENABLE_TRACE_PARAMETERS args={0};args.Version=ENABLE_TRACE_PARAMETERS_VERSION_2;args.EnableFilterDesc=&desc;args.FilterDescCount=1;
 HANDLE thread=NULL;
 DWORD stop=0,return_thread=0;
 rv=EnableTraceEx2(session,&d3d9,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,2,0,1000,&args);
 if(rv!=ERROR_SUCCESS){fprintf(stderr,"provider %lu\n",rv);goto end;}
 EVENT_TRACE_LOGFILEW lf={0};
 lf.LoggerName=key;
 lf.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_RAW_TIMESTAMP;
 lf.EventRecordCallback=collect;
 reader=OpenTraceW(&lf);
 if(reader==INVALID_PROCESSTRACE_HANDLE){rv=GetLastError();fprintf(stderr,"reader %lu\n",rv);goto end;}
 thread=CreateThread(NULL,0,consume,NULL,0,NULL);
 if(!thread){rv=GetLastError();goto end;}
 fprintf(stderr,"QPC %lld\n",(long long)freq.QuadPart);fflush(stderr);
 if(WaitForSingleObject(proc,225000)!=WAIT_OBJECT_0)rv=ERROR_TIMEOUT;
end:
 stop=ControlTraceW(session,NULL,p,EVENT_TRACE_CONTROL_STOP);
 if(thread){
    if(WaitForSingleObject(thread,6000)!=WAIT_OBJECT_0)rv=ERROR_TIMEOUT;
    else GetExitCodeThread(thread,&return_thread);
    CloseHandle(thread);
 }
 if(reader && reader!=INVALID_PROCESSTRACE_HANDLE)CloseTrace(reader);
 CloseHandle(proc);
 fprintf(stderr,"present %u other %u dropped %lu stop %lu rc %lu thread %lu\n",seen,other,p->EventsLost,stop,rv,return_thread);
 return rv||stop||return_thread||other||p->EventsLost?4:(seen?0:5);
}
