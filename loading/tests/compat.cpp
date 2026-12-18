// Optional argument: the unmodified Windows x64 768513 client, read only.
// All modified test cases are private byte vectors. Never execute any of them.
#include "compat.hpp"
#include "method_table.hpp"
#include <fstream>
#include <cstdio>
int main(int argc,char** argv){
    using namespace dst768513;
    uintptr_t entries[16]={0,123,0,0,0,456};
    auto find=[&](){return simulation_table(reinterpret_cast<const unsigned char*>(entries),sizeof(entries),123,456);};
    if(find()!=sizeof(uintptr_t))return 7;
    entries[1]=0;entries[8]=123;entries[12]=456;
    if(find()!=8*sizeof(uintptr_t))return 8;
    entries[1]=123;
    if(find()!=SIZE_MAX)return 9;
    if(compatible_bytes({})||compatible_bytes(std::vector<UCHAR>(imageEnd)))return 1;
    if(argc==1){
        std::puts("PASS short and unknown images rejected");
        return 0;
    }
    const auto file=std::filesystem::path(argv[1]);
    if(!compatible_client(file))return 2;
    std::ifstream in(file,std::ios::binary);
    std::vector<UCHAR> client(imageEnd);
    if(!in.read(reinterpret_cast<char*>(client.data()),imageEnd))return 3;
    if(simulation_table(client.data()+0x4be400,0xf0fcf,0x14002bb50ULL,0x14002fa10ULL)!=0x4c64e0-0x4bf000)return 10;
    for(auto i:{0x150,0x1a0,0x1f0,0x647e00,0x6d19ff})client[i]^=1;
    if(!compatible_bytes(client))return 4;
    for(auto i:{0x14a,0x208,0x500,0x4872e0,0x647dff,0x6d1a00,0x6dffff}){
        client[i]^=1;
        if(compatible_bytes(client))return 5;
        client[i]^=1;
    }
    auto provenance=client;
    for(auto i:{0x90,0x135,0x162,0x163,0x18c,0x18f})provenance[i]^=7;
    if(!compatible_bytes(provenance))return 15;
    for(auto i:{0x3c,0x80,0x84,0x138,0x13c,0x140,0x148,0x161,0x164,0x18b,0x190,0x1a4,0x1a6,0x1d0}){
        auto v=provenance;v[i]^=1;
        if(classify_bytes(v)!=Compatibility::portable)return 16;
    }
    auto stamped=client;
    std::memcpy(&stamped[0x4efc8c],"768514",6);
    stamped[0x5549c8]^=1;stamped[0x4c0c04]^=1;stamped[0x5af334]^=1;
    if(classify_bytes(stamped)!=Compatibility::native)return 11;
    stamped[0x5afa28]^=1;
    if(classify_bytes(stamped)!=Compatibility::loader||compatible_bytes(stamped))return 12;
    auto unknown=stamped;unknown[0x4efc8c]='?';
    if(classify_bytes(unknown)!=Compatibility::portable)return 13;
    for(auto i:{0x4c0c0c,0x5549c0,0x1000,0x398110,0x4c58e0,0x5ffe10,0x647c01,0x6d1a04}){
        auto bad=stamped;bad[i]^=1;
        if(classify_bytes(bad)!=Compatibility::portable)return 14;
    }
    client.pop_back();
    if(compatible_bytes(client))return 6;
    std::puts("PASS 768513 client, metadata, layout, code, data, relocations and truncation");
}
