#include <stdint.h>
/* Test-only Win64 time source for disposable, local server copies.
   No background threads, hooks, log writes or process-wide settings.
   Built explicitly outside the product. Never linked into FrameLab. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
typedef struct lua_State lua_State;
typedef void (*lua_number_fn)(lua_State *, double);
static lua_number_fn push;
static double scale;
static int resolve_api(void){
    HMODULE h=GetModuleHandleW(L"lua51DS.dll");
    LARGE_INTEGER f;
    if(!h || !QueryPerformanceFrequency(&f) || f.QuadPart<1)return 0;
    push=(lua_number_fn)(uintptr_t)GetProcAddress(h,"lua_pushnumber");
    scale=1000.0/(double)f.QuadPart;
    return push!=NULL;
}
__declspec(dllexport) int luaopen_fl9_clock(lua_State *L){
    ULONG64 c=0;
    LARGE_INTEGER t;
    if(!push && !resolve_api())return 0;
    if(!QueryThreadCycleTime(GetCurrentThread(),&c) || !QueryPerformanceCounter(&t))return 0;
    push(L,(double)t.QuadPart*scale);push(L,(double)c);
    return 2;
}
__declspec(dllexport) int luaopen_fl9_faults(lua_State *L){
    PROCESS_MEMORY_COUNTERS info;
    if(!push && !resolve_api())return 0;
    if(!K32GetProcessMemoryInfo(GetCurrentProcess(),&info,sizeof(info)))return 0;
    push(L,(double)info.PageFaultCount);
    return 1;
}
