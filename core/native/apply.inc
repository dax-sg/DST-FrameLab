/* Game main thread, at world bootstrap, before the first simulated step.
 * No published engine pointer refers to writable stub storage.
 */
#include "../physics/slab.h"
static DWORD g_fastanim_tls_idx = TLS_OUT_OF_INDEXES;
static void fl_drop_plan(void) {
    fl_slab_cancel();
    if (g_fastanim_tls_idx!=TLS_OUT_OF_INDEXES) {
        TlsFree(g_fastanim_tls_idx);
        g_fastanim_tls_idx=TLS_OUT_OF_INDEXES;
    }
    if (g_srv_island) VirtualFree(g_srv_island,0,MEM_RELEASE);
    g_srv_island=NULL;
    g_srv_island_used=g_srv_island_cap=0;
    fl_count=0;
}
static int fl_page_count;
static int fl_commit(void) {
    int leaders[sizeof fl_plan/sizeof fl_plan[0]];
    fl_page_count=0;
    DWORD discard;
    if (!fl_count) return 0;
    if (g_srv_island &&
        (!VirtualProtect(g_srv_island,g_srv_island_cap,PAGE_EXECUTE_READ,&discard) ||
         !FlushInstructionCache(GetCurrentProcess(),g_srv_island,g_srv_island_used))) return 0;
    int held=0,checked=0;
    for (;checked<fl_count;++checked) {
        FlChange *e=&fl_plan[checked];
        int page=0;
        while(page<held && ((uintptr_t)fl_plan[leaders[page]].address>>12)!=
                            ((uintptr_t)e->address>>12))++page;
        if(page==held){
            MEMORY_BASIC_INFORMATION info;
            if(!VirtualQuery(e->address,&info,sizeof info) || info.State!=MEM_COMMIT ||
               (info.Protect&(PAGE_GUARD|PAGE_NOACCESS)))break;
            const DWORD exec=info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY);
            const DWORD protection=exec?PAGE_EXECUTE_READWRITE:PAGE_READWRITE;
            if(memcmp(e->address,e->before,e->length)!=0 ||
               !VirtualProtect(e->address,e->length,protection,&e->protection))break;
            leaders[held++]=checked;
        }else if(memcmp(e->address,e->before,e->length)!=0)break;
    }
    int ok=checked==fl_count;
    fl_page_count=held;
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
        const int index=leaders[--held];
        FlChange *e=&fl_plan[index];
        if (!VirtualProtect(e->address,e->length,e->protection,&discard))
            fl_log("Could not restore page attributes for change %d, error=%lu",index,GetLastError());
    }
    if (ok) fl_slab_publish();
    return ok;
}
