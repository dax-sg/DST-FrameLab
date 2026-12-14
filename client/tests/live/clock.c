/* QA-only read-only timer for a client using the ordinary LuaJIT2 3.6.1 VM. */
#include <windows.h>
#include <stdint.h>
typedef void (*Push)(void*,double);
static Push push;
__declspec(dllexport) int fl_client_qpc(void *L) {
    if(!push) {
        HMODULE vm=GetModuleHandleW(L"lua51DS.dll");
        if(!vm)return 0;
        push=(Push)(void*)GetProcAddress(vm,"lua_pushnumber");
        if(!push)return 0;
    }
    LARGE_INTEGER now,freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    push(L,(double)now.QuadPart);
    push(L,(double)freq.QuadPart);
    return 2;
}
