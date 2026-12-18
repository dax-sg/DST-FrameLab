#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <filesystem>
#include <vector>
#include <array>
#include <cstring>
#include <string_view>

namespace dst768513 {
// Immutable fingerprints cover every instruction, the ABI tables, section
// headers, unwind metadata, TLS and relocations. All ranges are from the
// audited client profile, never read from candidate section headers.
enum class Compatibility { portable,loader,native };
inline const char* label(Compatibility c)noexcept{
    switch(c){
    case Compatibility::native:return "layout-768513";
    case Compatibility::loader:return "libraries-only";
    default:return "public-lua";
    }
}
inline constexpr DWORD imageEnd=0x6e0000;
inline bool match_range(UCHAR* p,DWORD n,std::string_view expected){
    std::array<UCHAR,32> h{};
    if(expected.size()!=64||BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,p,n,h.data(),32))return false;
    constexpr char hex[]="0123456789abcdef";
    for(size_t i=0;i<h.size();++i)
        if(expected[i*2]!=hex[h[i]>>4]||expected[i*2+1]!=hex[h[i]&15])return false;
    return true;
}
inline Compatibility classify_bytes(std::vector<UCHAR> bytes){
    if(bytes.size()<imageEnd)return Compatibility::portable;
    auto p=bytes.data();
    for(auto c:std::string_view(reinterpret_cast<const char*>(p+0x4efc8c),6))
        if(c<'0'||c>'9')return Compatibility::portable;
    // Only non-executable metadata is variable. Keep import/export tables,
    // CodeView signature, debug record sizes and RVAs under verification.
    for(auto stamp:{0x150,0x1a0,0x4c0c04,0x5af334})std::memset(p+stamp,0,4);
    std::memset(p+0x1f0,0,8);      // certificate file offset/size
    std::memset(p+0x647e00,0,0x6d1a00-0x647e00);
    std::memset(p+0x4efc8c,0,6);  // numeric build label
    std::memset(p+0x5549c4,0,98); // PDB identifier, age and path
    // Ignore build provenance only within a structurally intact Rich record.
    // Neither PE offsets nor section boundaries come from the candidate file.
    auto word=[&](size_t index){DWORD x;std::memcpy(&x,p+index,sizeof x);return x;};
    const auto key=word(0x13c);
    if(!key||std::memcmp(p+0x138,"Rich",4)||(word(0x80)^key)!=0x536e6144||
       word(0x84)!=key||word(0x88)!=key||word(0x8c)!=key)return Compatibility::portable;
    std::memset(p+0x80,0,0xc0); // build tool identifiers and counts
    std::memset(p+0x162,0,2);  // linker version only
    std::memset(p+0x18c,0,4);  // image version, not OS/subsystem
    if(!match_range(p,0x5af400,"dd02f6e132c7014b717dfd9789387513938d4b85ad48298d0f020adcfd858517")||
       !match_range(p+0x5ffe00,imageEnd-0x5ffe00,"9dde56d1d12207473b032ecb1c16a5641b38face19aaac83d8a4dd5cf59933f6"))
        return Compatibility::portable;
    // A different initialized-data snapshot never authorizes renderer,
    // ZIP, audio, reset, or world-cleanup entry points. The library callback
    // additionally requires the live, unique read-only method table.
    return match_range(p+0x5af400,0x50a00,"22f924a710796505ecd4fb3d05adc31cd4d0a10ff26b400382e98f83ce17bcf7")
           ?Compatibility::native:Compatibility::loader;
}
inline Compatibility classify_client(const std::filesystem::path& path)try{
    std::vector<UCHAR> bytes(imageEnd);
    HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return Compatibility::portable;
    DWORD n=0;
    bool ok=ReadFile(f,bytes.data(),imageEnd,&n,nullptr)!=FALSE;
    CloseHandle(f);
    if(!ok||n!=imageEnd)return Compatibility::portable;
    return classify_bytes(std::move(bytes));
}catch(...){return Compatibility::portable;}
inline bool compatible_bytes(std::vector<UCHAR> bytes){return classify_bytes(std::move(bytes))==Compatibility::native;}
inline bool compatible_client(const std::filesystem::path& path){return classify_client(path)==Compatibility::native;}
}
