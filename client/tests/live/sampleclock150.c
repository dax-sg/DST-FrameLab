/* QA only. Exposes two ordinary Lua C functions with no Lua stack access.
   The sample loop only uses the Win32 monotonic clock and private memory. */
#include <windows.h>
#include <stdint.h>
extern IMAGE_DOS_HEADER __ImageBase;
static int64_t slots[8194];
static unsigned next=1;
static int flushed;
__declspec(dllexport) int count_sample(void *unused){
    LARGE_INTEGER q;
    (void)unused;
    if (next<8194 && QueryPerformanceCounter(&q)) slots[next++]=q.QuadPart;
    return 0;
}
__declspec(dllexport) int finish_samples(void *unused){
    (void)unused;
    LARGE_INTEGER f;
    wchar_t path[512];
    if(flushed || !QueryPerformanceFrequency(&f)) return 0;
    slots[0]=f.QuadPart;
    DWORD n=GetModuleFileNameW((HINSTANCE)&__ImageBase,path,500);
    if(!n || n>=500) return 0;
    path[n++]=L'.'; path[n++]=L'b';path[n++]=L'i';path[n++]=L'n';path[n]=0;
    HANDLE h=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h!=INVALID_HANDLE_VALUE){
        DWORD bytes=0;
        if(WriteFile(h,slots,next*sizeof(slots[0]),&bytes,NULL) && bytes==next*sizeof(slots[0])) flushed=1;
        CloseHandle(h);
    }
    return 0;
}
