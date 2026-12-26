#include "resources.hpp"
// V5 volatile store. No disk file, no persistent key, no serialized pointers.
// Sharing requires an explicit 256-bit session secret inherited by trusted
// clients. The mapping name contains only a one-way identifier. Never pass
// unverified shared bytes to Lua, the translator or the graphics driver.
#include "ram_store.hpp"
#include "options.hpp"
#include <bcrypt.h>
#include <array>
#include <algorithm>
#include <mutex>
#include <vector>
#include <unordered_map>
#include <limits>

namespace dst768513::ram {
namespace {
constexpr DWORD capacity=96u<<20;
constexpr DWORD tagSize=32, idSize=32;
constexpr size_t limits[]={32u<<20,48u<<20,16u<<20};
constexpr size_t entryLimit=32768;
constexpr DWORD version=0x34545344;
using Secret=std::array<UCHAR,32>;
std::string hash(View data,const Secret* secret=nullptr){
    if(data.size()>UINT32_MAX)return {};
    std::string s(32,0);
    auto alg=secret?BCRYPT_HMAC_SHA256_ALG_HANDLE:BCRYPT_SHA256_ALG_HANDLE;
    auto key=secret?const_cast<PUCHAR>(secret->data()):nullptr;
    auto bytes=reinterpret_cast<PUCHAR>(const_cast<char*>(data.data()));
    if(BCryptHash(alg,key,secret?32:0,bytes,ULONG(data.size()),
                  reinterpret_cast<PUCHAR>(s.data()),32))return {};
    return s;
}
struct Shared {
    Secret secret{};
    HANDLE writer=nullptr,mapping=nullptr;
    char* view=nullptr;
    DWORD end=8;
    struct Offset {DWORD pos,len;};
    std::unordered_map<std::string,Offset> offsets;
    static int hex(wchar_t c){
        if(c>=L'0'&&c<=L'9')return c-L'0';
        if(c>=L'a'&&c<=L'f')return c-L'a'+10;
        if(c>=L'A'&&c<=L'F')return c-L'A'+10;
        return -1;
    }
    bool identify(std::wstring& name){
        if(!setting("DSTFAST_SESSION",1))return false;
        wchar_t raw[66]{};
        if(GetEnvironmentVariableW(L"DSTFAST_SESSION_KEY",raw,66)!=64)return false;
        for(size_t i=0;i<32;i++){
            auto hi=hex(raw[2*i]),lo=hex(raw[2*i+1]);
            if(hi<0||lo<0)return false;
            secret[i]=UCHAR((hi<<4)|lo);
        }
        SecureZeroMemory(raw,sizeof raw);
        auto d=hash({reinterpret_cast<const char*>(secret.data()),secret.size()});
        if(d.size()!=32)return false;
        name=L"Local\\DSTFastV5-";
        constexpr wchar_t digits[]=L"0123456789abcdef";
        for(unsigned char b:d){name+=digits[b>>4];name+=digits[b&15];}
        return true;
    }
    void open(Stats& stats){
        std::wstring name;
        if(!identify(name))return;
        writer=CreateMutexW(nullptr,FALSE,(name+L"-writer").c_str());
        if(!writer||GetLastError()==ERROR_ALREADY_EXISTS)return;
        // Only the explicit keeper may create this pagefile-backed mapping.
        mapping=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name.c_str());
        if(!mapping)return;
        view=static_cast<char*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,capacity));
        if(!view)return;
        stats.connected=true;
        DWORD magic=0,length=0;
        std::memcpy(&magic,view,4);std::memcpy(&length,view+4,4);
        if(magic!=version||length<8||length>capacity){
            if(magic||length)++stats.rejected;
            std::memcpy(view,&version,4);std::memcpy(view+4,&end,4);
            return;
        }
        // Sizes can only bound copies. Authentication is checked on each
        // private copy before accepting a hit, even if the mapping changes.
        while(end<length){
            DWORD n=0;
            if(length-end<4+idSize+tagSize||offsets.size()>=entryLimit)break;
            std::memcpy(&n,view+end,4);
            if(n<=idSize||n>limits[1]+idSize||n>length-end-4-tagSize)break;
            offsets[std::string(view+end+4,idSize)]={end+4,n};
            end+=4+n+tagSize;
        }
        if(end!=length){++stats.rejected;std::memcpy(view+4,&end,4);}
    }
    std::string read(const std::string& id,size_t limit,Stats& stats){
        auto it=offsets.find(id);
        if(it==offsets.end())return {};
        auto [pos,n]=it->second;
        if(n>limit+idSize)return {};
        std::string payload(view+pos,n+tagSize);
        auto expected=hash({payload.data(),n},&secret);
        unsigned mismatch=0;
        if(expected.size()!=tagSize)return {};
        for(size_t i=0;i<tagSize;i++)mismatch|=unsigned(expected[i]^payload[n+i]);
        if(mismatch||payload.compare(0,idSize,id)){
            ++stats.rejected;offsets.erase(it);return {};
        }
        ++stats.shared;
        return payload.substr(idSize,n-idSize);
    }
    bool append(const std::string& id,View bytes,Stats& stats){
        if(!view||offsets.contains(id)||offsets.size()>=entryLimit)return false;
        const DWORD n=DWORD(idSize+bytes.size());
        if(n+4+tagSize>capacity-end)return false;
        std::string payload=id;payload+=bytes;
        auto tag=hash(payload,&secret);
        if(tag.size()!=tagSize)return false;
        std::memcpy(view+end,&n,4);
        std::memcpy(view+end+4,payload.data(),n);
        std::memcpy(view+end+4+n,tag.data(),tagSize);
        offsets.emplace(id,Offset{end+4,n});
        end+=4+n+tagSize;
        MemoryBarrier();
        std::memcpy(view+4,&end,4);
        ++stats.published;
        return true;
    }
    ~Shared(){
        SecureZeroMemory(secret.data(),secret.size());
        if(view)UnmapViewOfFile(view);
        if(mapping)CloseHandle(mapping);
        if(writer)CloseHandle(writer);
    }
};
struct Store {
    std::mutex lock;
    Stats counters;
    Shared shared;
    std::unordered_map<std::string,std::string> items;
    size_t used[3]{};
    Store(){shared.open(counters);}
    ~Store(){fl8::drop(fl8::LocalRam,counters.bytes);}
    bool remember(Type type,const std::string& id,View bytes){
        // Shaders already have their own process-local cache.
        const size_t i=size_t(type);
        if(type==Type::shader||items.size()>=entryLimit||bytes.size()>limits[i]-used[i])return false;
        if(items.emplace(id,bytes).second){
            used[i]+=bytes.size();counters.bytes+=bytes.size();
            fl8::add(fl8::LocalRam,bytes.size());
            return true;
        }
        return false;
    }
};
Store& store(){static Store value;return value;}
}
std::string digest(View bytes){return hash(bytes);}
std::string key(Type type,std::initializer_list<View> pieces){
    std::string input="DSTFast.Win64.v5.1";
    input+=char(type);
    for(auto part:pieces){
        size_t len=part.size();
        input.append(reinterpret_cast<const char*>(&len),sizeof len);
        input+=part;
    }
    return hash(input);
}
std::string fetch(Type type,const std::string& id){
    if(id.size()!=idSize)return {};
    auto& s=store();
    std::lock_guard guard(s.lock);
    auto found=s.items.find(id);
    if(found!=s.items.end()){++s.counters.local;return found->second;}
    auto value=s.shared.read(id,limits[size_t(type)],s.counters);
    if(!value.empty())s.remember(type,id,value);
    return value;
}
bool put(Type type,const std::string& id,View bytes){
    if(id.size()!=idSize||bytes.empty()||bytes.size()>limits[size_t(type)])return false;
    auto& s=store();
    std::lock_guard guard(s.lock);
    if(s.items.contains(id))return false;
    const bool local=s.remember(type,id,bytes);
    const bool shared=s.shared.append(id,bytes,s.counters);
    if(local||shared)++s.counters.saved;
    return local||shared;
}
Stats stats(){auto& s=store();std::lock_guard guard(s.lock);return s.counters;}
}
