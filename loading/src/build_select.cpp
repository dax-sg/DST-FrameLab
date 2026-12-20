// Exact file identity precedes all private ABI access. Read at most one known
// executable, once on the owner thread. Never select an ABI from version.txt.
#include "build_select.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <vector>
#include <cstring>
namespace flprofile {
struct Identity {int build; bool client; DWORD size; const char* hex;};
constexpr Identity known[]={
#define FL_IMAGE(build,client,size,hash) {build,client,size,hash},
#include "../../profiles/identities.inc"
#undef FL_IMAGE
};
struct File {
    HANDLE value;
    ~File(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
int identify(const std::filesystem::path& path,bool client) noexcept try {
    const auto leaf=path.filename();
    if(_wcsicmp(leaf.c_str(),client?L"dontstarve_steam_x64.exe":
            L"dontstarve_dedicated_server_nullrenderer_x64.exe"))return 0;
    File f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)};
    LARGE_INTEGER sz{};
    if(f.value==INVALID_HANDLE_VALUE||!GetFileSizeEx(f.value,&sz))return 0;
    bool possible=false;
    for(const auto& row:known)if(row.client==client&&row.size==sz.QuadPart)possible=true;
    if(!possible)return 0;
    std::vector<UCHAR> file(static_cast<size_t>(sz.QuadPart));
    DWORD n=0;
    if(!ReadFile(f.value,file.data(),DWORD(file.size()),&n,nullptr)||n!=file.size())return 0;
    std::array<UCHAR,32> sha{};
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,file.data(),n,sha.data(),DWORD(sha.size())))return 0;
    constexpr char digits[]="0123456789abcdef";
    char text[65]{};
    for(size_t i=0;i<sha.size();++i){text[2*i]=digits[sha[i]>>4];text[2*i+1]=digits[sha[i]&15];}
    for(const auto& row:known)
        if(row.client==client&&row.size==n&&std::strcmp(row.hex,text)==0)return row.build;
    return 0;
}catch(...){return 0;}
}
int fl_current_build() noexcept {
    static const int build=[]() noexcept {
        try {
            wchar_t module[32768]{};
            const DWORD n=GetModuleFileNameW(nullptr,module,32768);
#ifdef FL_LOADING_CLIENT
            constexpr bool client=true;
#else
            constexpr bool client=false;
#endif
            if(n>0&&n<32768)return flprofile::identify(module,client);
        }catch(...){}
        return 0;
    }();
    return build;
}
const char* fl_build_label() noexcept {
    switch(fl_current_build()){
    case 765779:return "layout-765779";
    case 768513:return "layout-768513";
    case 768736:return "layout-768736";
    default:return "public-lua";
    }
}
#ifndef FL_PROFILE_TEST
extern "C" {
struct lua_State;
int fl_open_765779(lua_State*);
int fl_open_768513(lua_State*);
int fl_open_768736(lua_State*);
__declspec(dllexport) int luaopen_framelab_dst(lua_State* L){
    switch(fl_current_build()){
    case 765779:return fl_open_765779(L);
    case 768513:return fl_open_768513(L);
    case 768736:return fl_open_768736(L);
    default:return 0;
    }
}
}
#endif
