/* Client resource gate. Never replace textures, shaders, or game assets.
 * Re-check the fixed allowlist when a new client Lua state is bound.
 * Fields and masks here have no effect on server logic or VM startup. */
typedef struct FlAnimFile {
    unsigned required_by;
    const wchar_t *relative;
    const char *sha256;
} FlAnimFile;
static const FlAnimFile fl_anim_files[]={
#include "animation_files.inc"
};
enum { FL_MASK_MOBS=2047u };
static int fl_anim_valid=-1;
static unsigned fl_asset_choice(const wchar_t *client_exe, int (*verify)(const wchar_t*,const char*)) {
    wchar_t path[2048];
    if(!client_exe || !verify || wcslen(client_exe)>=sizeof(path)/sizeof(path[0])-96)return 0;
    wcscpy(path,client_exe);
    wchar_t *p=wcsrchr(path,L'\\');
    if(!p || _wcsicmp(p+1,L"dontstarve_steam_x64.exe"))return 0;
    *p=0;
    p=wcsrchr(path,L'\\');
    if(!p || _wcsicmp(p+1,L"bin64"))return 0;
    wcscpy(p+1,L"data\\");
    size_t prefix=wcslen(path);
    unsigned mask=FL_MASK_MOBS;
    for(size_t j=0;mask && j<sizeof(fl_anim_files)/sizeof(*fl_anim_files);j++){
        const FlAnimFile *file=&fl_anim_files[j];
        if(!(mask&file->required_by))continue;
        if(prefix+wcslen(file->relative)>=sizeof(path)/sizeof(path[0]))return 0;
        wcscpy(path+prefix,file->relative);
        for(p=path+prefix;*p;p++)if(*p==L'/')*p=L'\\';
        if(verify(path,file->sha256)!=1)mask&=~file->required_by;
    }
    return mask;
}
static int fl_verified_animation_files(void) {
    if(!fl_client || !fl_batch_allowed || fl_state!=1 || fl_abi!=1)return 0;
    if(fl_anim_valid<0){
        wchar_t path[2048];
        DWORD len=GetModuleFileNameW(NULL,path,2048);
        fl_anim_valid=len && len<2048 ? (int)fl_asset_choice(path,fl_hash_file) : 0;
    }
    return fl_anim_valid;
}
