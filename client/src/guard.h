/* FrameLab: preflight checks for the two supported Windows binaries.
 * No file is patched, no probing for alternative offsets after an update.
 */
#include <bcrypt.h>
#include <wchar.h>
static int fl_hash_file(const wchar_t *path,const char *digest_hex) {
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                         NULL,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if (f==INVALID_HANDLE_VALUE) return -3;
    BCRYPT_ALG_HANDLE alg=NULL;
    BCRYPT_HASH_HANDLE h=NULL;
    DWORD got=0;
    unsigned char buf[16384],digest[32];
    int status=-3;
    if (BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0)<0 ||
        BCryptCreateHash(alg,&h,NULL,0,NULL,0,0)<0) goto done;
    do {
        if (!ReadFile(f,buf,sizeof(buf),&got,NULL)) goto done;
        if (got && BCryptHashData(h,buf,got,0)<0) goto done;
    } while (got);
    if (BCryptFinishHash(h,digest,sizeof(digest),0)<0) goto done;
    status=1;
    for (int i=0;i<32;i++) {
        const char *hex="0123456789abcdef";
        if (digest_hex[i*2]!=hex[digest[i]>>4] ||
            digest_hex[i*2+1]!=hex[digest[i]&15]) status=-4;
    }
done:
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg,0);
    CloseHandle(f);
    return status;
}
/* The external package is coupled to the 3.6.1 core event ordering.
 * Do not start engine edits if Steam has replaced that host. */
static int fl_host_module(const wchar_t *name,const char *hash) {
    HMODULE module=GetModuleHandleW(name);
    wchar_t path[2048];
    if (!module) return 0;
    DWORD len=GetModuleFileNameW(module,path,2048);
    return len && len<2048 && fl_hash_file(path,hash)==1;
}
static int fl_known_host(void) {
    return fl_host_module(L"Injector.dll","eec70ba34c2cffbd19bf9f3c72abdb2805dc6dc4dc57281dfdad22e8fd9a18c0") &&
           fl_host_module(L"plugin_core_vm.dll","2defadab84b6c447211c98e1d08bff30a2e3b237c05e44c89905e666f2c21df1");
}

static int fl_known_game(int client) {
    static const wchar_t *const names[] = {
        L"dontstarve_dedicated_server_nullrenderer_x64.exe",
        L"dontstarve_steam_x64.exe"
    };
    static const char *const expected[] = {
        "79ac1d23535e2e3ce37ca347b47742c97cca20be889815dc2795d6e4c43dd5f3",
        "ade24a494876e67330cd6bdbacf6f6f9cfbbe45d4b07833182d2e384806d4100"
    };
    wchar_t path[2048];
    DWORD n=GetModuleFileNameW(NULL,path,2048);
    if (!n || n>=2048) return -1;
    const wchar_t *base=wcsrchr(path,L'\\');
    if (!base || _wcsicmp(base+1,names[client])) return -1;
    g_srv_base=(uintptr_t)GetModuleHandleW(NULL);
    g_srv_rvas=client?&g_sj_win64_rvas_cli_765779:&g_sj_win64_rvas_srv_765779;
    const IMAGE_DOS_HEADER *dos=(const IMAGE_DOS_HEADER*)g_srv_base;
    if (!dos || dos->e_magic!=IMAGE_DOS_SIGNATURE) return -1;
    const IMAGE_NT_HEADERS64 *pe=(const IMAGE_NT_HEADERS64*)(g_srv_base+dos->e_lfanew);
    if (pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64 ||
        pe->FileHeader.TimeDateStamp!=g_srv_rvas->timestamp ||
        pe->OptionalHeader.SizeOfImage!=g_srv_rvas->size_of_image ||
        pe->OptionalHeader.AddressOfEntryPoint!=g_srv_rvas->entry_point) return -2;
    return fl_hash_file(path,expected[client]);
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
        start<g_srv_base || start-g_srv_base>g_srv_rvas->size_of_image-n ||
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
