/* FrameLab Win64. Select the role's RVA map. The plan validates signatures
 * in the live image before publication. The bundled entry also checks the executable identity. */
#include <wchar.h>
static int fl_known_host(void) {
    HMODULE core=GetModuleHandleW(L"plugin_core_vm.dll");
    return core && GetProcAddress(core,"DS_LUAJIT_get_vm_type_name")!=NULL;
}

/* Check that offsets up to the last referenced data page are readable in
 * this mapping. There is no equality test for the size of the PE image.
 * In particular .rsrc, certificates and discarded relocation data are free
 * to change. Do this once at startup, never in the simulation loop. */
static int fl_map_readable(uintptr_t base, size_t span) {
    if (!base || !span || base+span<base) return 0;
    for (uintptr_t p=base;p<base+span;) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery((const void*)p,&m,sizeof(m)) ||
            (uintptr_t)m.AllocationBase!=base || m.State!=MEM_COMMIT ||
            (m.Protect&(PAGE_NOACCESS|PAGE_GUARD)) ||
            !(m.Protect&(PAGE_READONLY|PAGE_READWRITE|PAGE_WRITECOPY|
                         PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))) return 0;
        uintptr_t next=(uintptr_t)m.BaseAddress+m.RegionSize;
        if (next<=p) return 0;
        p=next;
    }
    return 1;
}
typedef struct FlChange {
    uint8_t *address;
    uint8_t before[64],after[64];
    size_t length;
    DWORD protection;
} FlChange;
static FlChange fl_plan[256];
static int fl_count;
static int fl_stage(void *address, const void *data, size_t n) {
    uintptr_t start=(uintptr_t)address;
    if (n==0 || n>sizeof(fl_plan[0].before) || fl_count>=256 ||
        start<g_srv_base || start-g_srv_base>g_srv_rvas->access_end-n ||
        start+n<start) return 0;
    if ((start>>12)!=((start+n-1)>>12)) {
        size_t first=4096u-(start&4095u);
        int mark=fl_count;
        if (fl_stage(address,data,first) &&
            fl_stage((uint8_t*)address+first,(const uint8_t*)data+first,n-first)) return 1;
        fl_count=mark;
        return 0;
    }
    for (int i=0;i<fl_count;i++) {
        uintptr_t lo=(uintptr_t)fl_plan[i].address;
        if (lo<start+n && lo+fl_plan[i].length>start) return 0;
    }
    FlChange *e=&fl_plan[fl_count++];
    e->address=address;
    e->length=n;
    memcpy(e->before,address,n);
    memcpy(e->after,data,n);
    return 1;
}

#if defined(FL_UNIT) && defined(FL_UNIT_PLAN)
#include "../tests/profile_plan.inc"
#endif
