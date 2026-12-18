#pragma once
// Optional session store. The game never starts a process or needs a helper.
// At most one game owns the writable view. All incoming data is untrusted.
#include "options.hpp"
#include <array>
#include <cstdint>
#include <cstring>
namespace dst768513 {
constexpr DWORD capacity=4u<<20;
constexpr size_t maxMembers=16384;
struct ShaderRecord {
    unsigned char key[32];
    uint32_t length;
    unsigned char bytes[16384];
};
struct SessionView {
    uint32_t format,plan_id,n,checksum;
    uint16_t order[maxMembers];
    uint32_t blobs;
    ShaderRecord records[192];
};
static_assert(sizeof(SessionView)<capacity);
struct SessionMemory {
    HANDLE owner=nullptr,mapping=nullptr;
    SessionView* data=nullptr;
    bool open(){
        if(data || owner || !setting("DSTFAST_SESSION",1))return false;
        owner=CreateMutexW(nullptr,TRUE,L"Local\\DSTFast768513V5Writer");
        if(!owner||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,
                                   capacity,L"Local\\DSTFast768513V5RAM");
        if(!mapping)return false;
        data=static_cast<SessionView*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,capacity));
        if(!data)return false;
        if(data->format!=0x76851305){
            std::memset(data,0,sizeof(*data));data->format=0x76851305;
        }
        return true;
    }
    ~SessionMemory(){
        if(data)UnmapViewOfFile(data);
        if(mapping)CloseHandle(mapping);
        if(owner)CloseHandle(owner);
    }
};
inline SessionMemory memory;
}
