/* Optional batching uses only the resources selected by the Lua controller.
 * Check the members used by each row, never a digest of the entire archive. */
enum { FL_BUILD_FILE=1, FL_ANIM_FILE=2, FL_SHADERS=4 };
static int fl_has_member(const SjWinZipIndex *zip,const char *name) {
    const SjWinZipEntry *e=sj_srv_zip_find(zip,name);
    const uint8_t *data;
    uint32_t size;
    return e && e->uncomp_size && sj_srv_zip_get_data_slice(zip,e,&data,&size) && size;
}
static int fl_asset_compatible(const wchar_t *path,unsigned needed) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                            NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER length;
    HANDLE map=NULL;
    if (GetFileSizeEx(file,&length) && length.QuadPart>=22 && length.QuadPart<=(256LL<<20))
        map=CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);
    CloseHandle(file);
    if (!map) return 0;
    const uint8_t *view=MapViewOfFile(map,FILE_MAP_READ,0,0,0);
    CloseHandle(map);
    if (!view) return 0;
    SjWinZipIndex zip;
    int ok=0;
    if (sj_srv_zip_parse(&zip,view,(size_t)length.QuadPart)) {
        ok=(!(needed&FL_BUILD_FILE) || fl_has_member(&zip,"build.bin")) &&
           (!(needed&FL_ANIM_FILE) || fl_has_member(&zip,"anim.bin")) &&
           (!(needed&FL_SHADERS) ||
            (fl_has_member(&zip,"shaders/anim.ksh") && fl_has_member(&zip,"shaders/anim_skinned.ksh") &&
             fl_has_member(&zip,"shaders/anim_bloom.ksh") && fl_has_member(&zip,"shaders/anim_bloom_skinned.ksh")));
        sj_srv_zip_free(&zip);
    }
    UnmapViewOfFile(view);
    return ok;
}
typedef struct FlAnimFile {
    unsigned required_by;
    const wchar_t *relative;
    unsigned members;
} FlAnimFile;
static const FlAnimFile fl_anim_files[]={
#include "animation_files.inc"
};
enum { FL_MASK_MOBS=2047u };
static int fl_anim_valid=-1;
static unsigned fl_asset_choice(const wchar_t *client_exe, int (*verify)(const wchar_t*,unsigned)) {
    wchar_t path[2048];
    if(!client_exe || !verify || wcslen(client_exe)>=sizeof(path)/sizeof(path[0])-96)return 0;
    wcscpy(path,client_exe);
    wchar_t *p=wcsrchr(path,L'\\');
    if(!p || !p[1])return 0;
    *p=0;
    p=wcsrchr(path,L'\\');
    if(!p || !p[1])return 0;
    wcscpy(p+1,L"data\\");
    size_t prefix=wcslen(path);
    unsigned mask=FL_MASK_MOBS;
    for(size_t j=0;mask && j<sizeof(fl_anim_files)/sizeof(*fl_anim_files);j++){
        const FlAnimFile *file=&fl_anim_files[j];
        if(!(mask&file->required_by))continue;
        if(prefix+wcslen(file->relative)>=sizeof(path)/sizeof(path[0]))return 0;
        wcscpy(path+prefix,file->relative);
        for(p=path+prefix;*p;p++)if(*p==L'/')*p=L'\\';
        if(verify(path,file->members)!=1)mask&=~file->required_by;
    }
    return mask;
}
static int fl_verified_animation_files(void) {
    if(!fl_context.process.client || !fl_batch_allowed || fl_context.process.state!=1 || fl_context.vm.abi!=1)return 0;
    if(fl_anim_valid<0){
        wchar_t path[2048];
        DWORD len=GetModuleFileNameW(NULL,path,2048);
        fl_anim_valid=len && len<2048 ? (int)fl_asset_choice(path,fl_asset_compatible) : 0;
    }
    return fl_anim_valid;
}
