#pragma once
#include "options.hpp"
#include <string>
#include <vector>

// Optional file overrides are local to this process. A relative name is resolved
// once against the working directory, the same way as the original fopen call.
namespace dstfiles {
namespace fs=std::filesystem;
inline std::string utf8(const fs::path& path) {
    auto text=path.u8string();
    return {reinterpret_cast<const char*>(text.data()),text.size()};
}
inline std::wstring variable(const wchar_t* name) {
    const DWORD size=GetEnvironmentVariableW(name,nullptr,0);
    if(!size || size>32768)return {};
    std::wstring value(size,L'\0');
    const DWORD n=GetEnvironmentVariableW(name,value.data(),size);
    if(!n || n>=size)return {};
    value.resize(n);
    return value;
}
inline fs::path local_path(const std::wstring& value) {
    if(value.empty())return {};
    auto name=fs::path(value).make_preferred().native();
    if(name.starts_with(L"\\\\?\\")) {
        if(name.size()<7 || name[5]!=L':' || name[6]!=L'\\')return {};
        name.erase(0,4);
    }
    if(name.starts_with(L"\\\\"))return {};
    std::wstring full(32768,L'\0');
    const DWORD size=GetFullPathNameW(name.c_str(),DWORD(full.size()),full.data(),nullptr);
    if(size<4 || size>=full.size())return {};
    full.resize(size);
    if(full[1]!=L':' || full[2]!=L'\\' || full.find(L':',2)!=std::wstring::npos)return {};
    const auto type=GetDriveTypeW(full.substr(0,3).c_str());
    if(type!=DRIVE_FIXED && type!=DRIVE_REMOVABLE && type!=DRIVE_RAMDISK)return {};
    return fs::path(full);
}

// Keep the file locked through verification and the LoadLibrary call. Symlinks,
// write-shared files, directories and devices are never accepted here.
struct ReadFileLock {
    HANDLE h=INVALID_HANDLE_VALUE;
    ReadFileLock()=default;
    ReadFileLock(const ReadFileLock&)=delete;
    ReadFileLock& operator=(const ReadFileLock&)=delete;
    ~ReadFileLock(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    bool read(const fs::path& file,DWORD maximum,std::string& data) {
        if(h!=INVALID_HANDLE_VALUE || file.empty())return false;
        h=CreateFileW(dst768513::win_path(file).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                      OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        BY_HANDLE_FILE_INFORMATION fi{};
        if(h==INVALID_HANDLE_VALUE || GetFileType(h)!=FILE_TYPE_DISK || !GetFileInformationByHandle(h,&fi) ||
           (fi.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
           fi.nFileSizeHigh || !fi.nFileSizeLow || fi.nFileSizeLow>maximum)return false;
        data.resize(fi.nFileSizeLow);
        DWORD actual{};
        return ReadFile(h,data.data(),fi.nFileSizeLow,&actual,nullptr) && actual==fi.nFileSizeLow;
    }
};
}
