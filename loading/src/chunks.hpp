#pragma once
#include "dstfast.hpp"
#include "ram_store.hpp"
#include "options.hpp"
#include <cstring>
#include <vector>
namespace dst768513 {
// Hash the loaded parser's backing image once, not just its filename or
// self-reported LuaJIT version. Unknown hosts continue through source.
inline std::string parser_identity(const Lua51& api) {
    HMODULE image=nullptr;
    if(!api.loadbuffer||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(api.loadbuffer),&image))return {};
    std::wstring path(32768,L'\0');
    const DWORD n=GetModuleFileNameW(image,path.data(),DWORD(path.size()));
    if(!n||n>=path.size())return {};
    path.resize(n);
    struct ScopedFile {
        HANDLE file;
        ~ScopedFile(){ if(file!=INVALID_HANDLE_VALUE)CloseHandle(file); }
    } handle{CreateFileW(win_path(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                          nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    LARGE_INTEGER length{};
    if(handle.file==INVALID_HANDLE_VALUE||!GetFileSizeEx(handle.file,&length)||
       length.QuadPart<1||length.QuadPart>(48ll<<20))return {};
    std::vector<char> bytes(size_t(length.QuadPart));
    DWORD got=0;
    if(!ReadFile(handle.file,bytes.data(),DWORD(bytes.size()),&got,nullptr)||got!=bytes.size())return {};
    return ram::digest({bytes.data(),bytes.size()});
}
using PushBytes=void (*)(lua_State*,const char*,size_t);
inline int chunk_access(lua_State* L,const Lua51& a,PushBytes push,bool save,
                        std::string_view archive={})try{
    size_t n=0,k=0,s=0;
    const char* name=a.tolstring(L,1,&n);
    const char* runtime=a.tolstring(L,2,&k);
    if(!name||!n||n>4095||!runtime||!k||k>4096||!push)return 0;
    static const auto parser=a.loadbuffer;
    if(a.loadbuffer!=parser)return 0;
    static const auto image=parser_identity(a);
    if(image.empty())return 0;
    const auto type=ram::Type::script;
    std::string id;
    if(archive.empty()){
        auto text=a.tolstring(L,3,&s);
        if(!text||s>16u<<20)return 0;
        auto signature=ram::digest({text,s});
        if(signature.empty())return 0;
        id=ram::key(type,{"explicit",image,{name,n},{runtime,k},signature});
    }else{
        id=ram::key(type,{"game",image,{name,n},{runtime,k},archive});
    }
    if(save){
        auto blob=a.tolstring(L,4,&s);
        if(blob&&s&&s<=16u<<20&&blob[0]==27)ram::put(type,id,{blob,s});
        return 0;
    }
    auto bytes=ram::fetch(type,id);
    if(bytes.empty())return 0;
    push(L,bytes.data(),bytes.size());
    return 1;
}catch(...){return 0;}
}
