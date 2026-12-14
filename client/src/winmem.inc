/* Windows client. The allocator choice belongs to LuaJIT2 and has already
 * been made when this mod loads. Do not replace a live allocator or trim
 * the working set. Restore inheritance only for our explicit launch marker. */
#include <psapi.h>
static int fl_alloc_notice;
static int fl_env_digit(const wchar_t *key,wchar_t value) {
    wchar_t text[4];
    return GetEnvironmentVariableW(key,text,4)==1 && text[0]==value;
}
static int fl_scoped_allocator(void) {
    if (!fl_env_digit(L"FRAMELAB_CLIENT_WINHEAP",L'1'))return 0;
    if (!fl_env_digit(L"DS_ALLOC_SHIM",L'0')) return -1;
    if (!SetEnvironmentVariableW(L"DS_ALLOC_SHIM",NULL))return -2;
    if (!SetEnvironmentVariableW(L"FRAMELAB_CLIENT_WINHEAP",NULL))return -3;
    return 1;
}
static double fl_app_mem(int key) {
    PROCESS_MEMORY_COUNTERS_EX info={0};
    info.cb=sizeof(info);
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&info,sizeof(info)))return -1;
    return (double)(key==92?info.PrivateUsage:info.WorkingSetSize)/1048576.0;
}
