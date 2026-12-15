/* Game main thread, at world bootstrap, before the first simulated step.
 * No published engine pointer refers to writable stub storage.
 */
static DWORD g_fastanim_tls_idx = TLS_OUT_OF_INDEXES;
static void fl_drop_plan(void) {
    if (g_fastanim_tls_idx!=TLS_OUT_OF_INDEXES) {
        TlsFree(g_fastanim_tls_idx);
        g_fastanim_tls_idx=TLS_OUT_OF_INDEXES;
    }
    if (g_srv_island) VirtualFree(g_srv_island,0,MEM_RELEASE);
    g_srv_island=NULL;
    g_srv_island_used=g_srv_island_cap=0;
    fl_count=0;
}
static int fl_commit(void) {
    DWORD discard;
    if (!fl_count) return 0;
    if (g_srv_island &&
        (!VirtualProtect(g_srv_island,g_srv_island_cap,PAGE_EXECUTE_READ,&discard) ||
         !FlushInstructionCache(GetCurrentProcess(),g_srv_island,g_srv_island_used))) return 0;
    int held=0;
    for (;held<fl_count;held++) {
        FlChange *e=&fl_plan[held];
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(e->address,&info,sizeof info) || info.State!=MEM_COMMIT ||
            (info.Protect&(PAGE_GUARD|PAGE_NOACCESS))) break;
        DWORD exec=info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY);
        DWORD protection=exec? PAGE_EXECUTE_READWRITE : PAGE_READWRITE;
        if (memcmp(e->address,e->before,e->length)!=0 ||
            !VirtualProtect(e->address,e->length,protection,&e->protection)) break;
    }
    int ok=held==fl_count;
    if (ok) {
        for (int i=0;i<fl_count;i++) {
            FlChange *e=&fl_plan[i];
            memcpy(e->address,e->after,e->length);
        }
        if (!FlushInstructionCache(GetCurrentProcess(),NULL,0)) {
            for (int i=0;i<fl_count;i++) {
                FlChange *e=&fl_plan[i];
                memcpy(e->address,e->before,e->length);
            }
            FlushInstructionCache(GetCurrentProcess(),NULL,0);
            ok=0;
        }
    }
    while (held>0) {
        FlChange *e=&fl_plan[--held];
        if (!VirtualProtect(e->address,e->length,e->protection,&discard))
            fl_log("Could not restore page attributes for change %d, error=%lu",held,GetLastError());
    }
    return ok;
}
