#pragma once
#include "options.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dst768513 {
namespace fs=std::filesystem;

namespace path_index {
inline bool ascii(std::string_view s){
    return std::none_of(s.begin(),s.end(),[](unsigned char c){return c>127;});
}
inline std::wstring wide(std::string_view s,UINT cp=CP_UTF8){
    if(s.empty()||s.size()>32767)return {};
    auto length=static_cast<int>(s.size());
    int n=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,s.data(),length,nullptr,0);
    if(n<=0)return {};
    std::wstring out(n,L'\0');
    if(MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,s.data(),length,out.data(),n)!=n)return {};
    return out;
}
inline std::string utf8(std::wstring_view s){
    if(s.empty()||s.size()>32767)return {};
    auto length=static_cast<int>(s.size());
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),length,nullptr,0,nullptr,nullptr);
    if(n<=0)return {};
    std::string out(n,'\0');
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),length,out.data(),n,nullptr,nullptr)!=n)return {};
    return out;
}
inline fs::path physical(const fs::path& base,std::string_view key){
    auto tail=wide(key);
    if(tail.empty())return {};
    std::replace(tail.begin(),tail.end(),L'/',L'\\');
    return base/tail;
}
// These are lookup keys only. A rejected key must never change the argument
// passed to the original Klei loader. Ignore aliases that could resolve to
// device names, 8.3 names, alternate streams or non-local namespaces.
inline bool component(std::string_view s){
    if(s.empty()||s.size()>3*255||s.back()=='.'||s.back()==' ')return false;
    // A script search checks the same component for every mod root.
    // Fuse the character scans, preserving the Unicode and device checks.
    static constexpr auto flags=[]{
        std::array<unsigned char,256> table{};
        for(unsigned i=0;i<32;++i)table[i]=1;
        table[127]=1;
        for(unsigned char c:std::string_view("<>:\"|?*~"))table[c]=1;
        for(unsigned i=128;i<256;++i)table[i]=2;
        return table;
    }();
    unsigned mask=0;
    unsigned char previous=0;
    for(unsigned char c:s) {
        mask|=flags[c];
        if(c=='.' && previous=='.')return false;
        previous=c;
    }
    if(mask&1)return false;
    if(mask&2){
        auto text=wide(s);
        if(text.empty()||text.size()>255)return false;
        // Win32 also treats superscript digits as DOS device suffixes.
        if(text.size()>=4&&(!_wcsnicmp(text.data(),L"COM",3)||!_wcsnicmp(text.data(),L"LPT",3))&&
           (text[3]==L'\u00b9'||text[3]==L'\u00b2'||text[3]==L'\u00b3'))return false;
    }else if(s.size()>255)return false;
    auto base=s.substr(0,s.find('.'));
    while(base.ends_with(' '))base.remove_suffix(1);
    if(base.size()==3&&(!_strnicmp(base.data(),"nul",3)||!_strnicmp(base.data(),"aux",3)||
                       !_strnicmp(base.data(),"con",3)||!_strnicmp(base.data(),"prn",3)))return false;
    if(base.size()==4&&base[3]>='0'&&base[3]<='9'&&
       (!_strnicmp(base.data(),"com",3)||!_strnicmp(base.data(),"lpt",3)))return false;
    if((base.size()==6&&!_strnicmp(base.data(),"conin$",6))||
       (base.size()==7&&!_strnicmp(base.data(),"conout$",7)))return false;
    return true;
}
inline std::string normalize(std::string_view raw,bool mod){
    if(raw.empty()||raw.size()>4095)return {};
    std::string s(raw);
    std::replace(s.begin(),s.end(),'\\','/');
    std::string_view rest(s);
    while(rest.starts_with("./"))rest.remove_prefix(2);
    if(mod){
        if(!rest.starts_with("../mods/"))return {};
        rest.remove_prefix(8);
    }
    size_t used=0;
    for(;;){
        auto slash=rest.find('/');
        auto part=rest.substr(0,slash);
        if(part!="."){
            if(!component(part))return {};
            if(used)s[used++]='/';
            if(part.data()!=s.data()+used)std::memmove(s.data()+used,part.data(),part.size());
            used+=part.size();
        }
        if(slash==rest.npos){
            if(part==".")return {};
            s.resize(used);
            return s;
        }
        rest.remove_prefix(slash+1);
    }
}
// Borrow only the exact result of normalize(). The view never outlives
// its source or caller-owned scratch. No filesystem answer is retained.
template<bool Mod>
inline std::string_view borrow_key(std::string_view raw,std::string& storage){
    if(raw.size()<=4095&&(!Mod||raw.starts_with("../mods/"))&&raw.find('\\')==raw.npos){
        const auto tail=Mod?raw.substr(8):raw;
        auto part=tail;
        for(;;){
            auto slash=part.find('/');
            auto segment=part.substr(0,slash);
            if(segment==".")break;
            if(!component(segment))return {};
            if(slash==part.npos)return tail;
            part.remove_prefix(slash+1);
        }
    }
    storage=normalize(raw,Mod);
    return storage;
}
inline std::string_view mod_key(std::string_view raw,std::string& storage){
    return borrow_key<true>(raw,storage);
}
inline std::string_view asset_key(std::string_view raw,std::string& storage){
    return borrow_key<false>(raw,storage);
}
inline bool valid_id(std::string_view id){
    if(id.empty()||id[0]=='0')return false;
    std::uint64_t value{};
    auto end=id.data()+id.size();
    auto parsed=std::from_chars(id.data(),end,value);
    return parsed.ec==std::errc{}&&parsed.ptr==end;
}
struct FileHandle {
    HANDLE h;
    explicit FileHandle(HANDLE file):h(file){}
    FileHandle(const FileHandle&)=delete;
    ~FileHandle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
inline bool ordinary_dir(const fs::path& dir){
    DWORD flags=GetFileAttributesW(win_path(dir).c_str());
    return flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_DIRECTORY)&&
           !(flags&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool absent_file(const fs::path& file){
    DWORD flags=GetFileAttributesW(win_path(file).c_str());
    DWORD error=GetLastError();
    return flags==INVALID_FILE_ATTRIBUTES&&(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND);
}
// Queries from Lua are UTF-8. If the same byte sequence can also denote a
// different existing ANSI path, leave the ambiguous result to the host.
inline bool unambiguous(const fs::path& base,std::string_view relative){
    if(ascii(relative)||GetACP()==CP_UTF8)return true;
    auto other=wide(relative,CP_ACP);
    if(other.empty()||other==wide(relative))return true;
    if(other.find_first_of(L"\\:*?\"<>|")!=other.npos)return false;
    std::replace(other.begin(),other.end(),L'/',L'\\');
    return absent_file(base/other);
}
// The game can keep an unpacked workshop mod alongside a binary list of
// manifest hashes. Recognize only its layout, never infer positive access from
// a hash or bypass the game's manifest filter on a file that exists.
inline bool ordinary_manifest(const fs::path& path){
    FileHandle file(CreateFileW(win_path(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|
                    FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(file.h==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};
    std::uint32_t header[3]{};
    DWORD bytes=0;
    return GetFileSizeEx(file.h,&size)&&ReadFile(file.h,header,sizeof(header),&bytes,nullptr)&&
           bytes==sizeof(header)&&!std::memcmp(header,"MNFS",4)&&header[1]==1&&
           size.QuadPart==12+4LL*header[2];
}
inline fs::path workshop_dir(const fs::path& data){
    fs::path dir;
    DWORD count=GetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",nullptr,0);
    if(count){
        if(count>32767)return {};
        std::wstring buf(count,L'\0');
        if(GetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",buf.data(),count)!=count-1)return {};
        buf.resize(count-1);
        dir=fs::path(buf).make_preferred();
        if(!dir.is_absolute())return {};
        for(const auto& part:dir)if(part==L".."||part==L".")return {};
        if(!dir.has_filename())dir=dir.parent_path();
    }else{
        // Resolve the actual data folder before looking up its Steam library.
        FileHandle file(CreateFileW(win_path(data).c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|
                        FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr));
        if(file.h==INVALID_HANDLE_VALUE)return {};
        DWORD n=GetFinalPathNameByHandleW(file.h,nullptr,0,0);
        if(!n||n>32767)return {};
        std::wstring out(n,L'\0');
        if(GetFinalPathNameByHandleW(file.h,out.data(),n,0)!=n-1)return {};
        out.resize(n-1);
        if(out.starts_with(L"\\\\?\\"))out.erase(0,4);
        auto common=fs::path(out).parent_path().parent_path();
        if(_wcsicmp(common.filename().c_str(),L"common")||
           _wcsicmp(common.parent_path().filename().c_str(),L"steamapps"))return {};
        dir=common.parent_path()/L"workshop"/L"content"/L"322330";
    }
    if(dir.root_name().native().size()!=2||dir.root_name().native()[1]!=L':'||
       !dir.has_relative_path()||GetDriveTypeW(dir.root_path().c_str())!=DRIVE_FIXED)return {};
    // Avoid following directory links when resolving a physical miss.
    for(auto p=dir;p.has_relative_path();p=p.parent_path())if(!ordinary_dir(p))return {};
    return dir;
}
} // namespace path_index

inline std::string data_key(std::string_view raw){return path_index::normalize(raw,false);}
}
