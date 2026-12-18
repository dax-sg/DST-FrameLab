#pragma once
#include <windows.h>
#include <cstring>
#include <cstdlib>
#include <filesystem>
namespace dst768513 {
unsigned config_value(const char* name, unsigned maximum);
inline unsigned setting(const char* name,unsigned def,unsigned maximum=1){
    const auto option=config_value(name,maximum);
    if(option<=maximum)return option;
    char value[16]{};
    auto len=GetEnvironmentVariableA(name,value,sizeof value);
    if(!len||len>=sizeof value)return def;
    for(unsigned i=0;i<len;i++)if(value[i]<'0'||value[i]>'9')return def;
    auto x=std::strtoul(value,nullptr,10);
    return x<=maximum?unsigned(x):def;
}
inline std::filesystem::path win_path(const std::filesystem::path& in){
    auto s=in.native();
    if(!in.is_absolute() || s.starts_with(L"\\\\?\\") || s.starts_with(L"\\\\.\\") ||
        s.size()<248 || setting("LOADPROF_NO_LONG_PATH",0))return in;
    s=in.lexically_normal().make_preferred().native();
    if(s.starts_with(L"\\\\"))return L"\\\\?\\UNC\\"+s.substr(2);
    if(s.size()>2&&s[1]==L':'&&s[2]==L'\\')return L"\\\\?\\"+s;
    return in;
}
}
