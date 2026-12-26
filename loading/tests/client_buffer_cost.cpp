// Offline full-hit fixture with local asset size metadata, no game state.
#include "client_buffer.hpp"
#include <vector>
#include <cstdio>
#include <chrono>
#include <algorithm>
using Byte=unsigned char;
struct Member { unsigned crc,packed,bytes,offset; };
struct Priority {const char* name; Member member;};
static constexpr Priority ordered[]={
#include "asset_order.inc"
};
static constexpr size_t span=192u<<20;
using Clock=std::chrono::steady_clock;
int main(){
    size_t worst=0;
    for(auto& entry:ordered)worst=std::max(worst,(size_t)entry.member.bytes);
    std::vector<Byte> input(span+200),output(worst+200),stream(span+200);
    for(size_t i=0;i<input.size();i++)input[i]=(i*11+45)&255;
    std::memcpy(stream.data(),input.data(),span+200);
    for(int round=-1;round<7;++round){
        for(int side=0;side<2;++side){
            unsigned mode=side^(round&1);
            size_t off=0,total=0,count=0,sum=0;
            double fill=0,copy=0;
            for(size_t k=470;k<std::size(ordered);k++){
                auto m=ordered[k].member;
                size_t n=m.bytes;
                if(n<1||n>span)continue;
                if(off+n+m.packed+128>span)off=0;
                Byte *d=output.data()+16;
                auto src=input.data()+off+(m.packed&63);
                auto t=Clock::now();
                auto a=input.data()+off;auto b=stream.data()+off;
                if(off+m.packed>=span)return 2;
                bool same=mode?fl11::buffer::equal(a,b,m.packed):!std::memcmp(a,b,m.packed);
                if(!same)return 3;
                asm volatile("":::"memory");
                const auto p=Clock::now();
                std::memcpy(d,src,n);
                asm volatile("":::"memory");
                const auto f=Clock::now();
                fill+=std::chrono::duration<double,std::milli>(p-t).count();
                copy+=std::chrono::duration<double,std::milli>(f-p).count();
                sum+=d[0]+d[n/2]+d[n-1];
                ++count;total+=n;off+=(n+m.packed+63)&~size_t(63);
                if(total>(640u<<20))break;
            }
            if(round>=0)std::printf("round=%d mode=%u avx=%d count=%zu checksum=%zu bytes=%zu equal_ms=%.4f copy_ms=%.4f\n",round,mode,!!__builtin_cpu_supports("avx2"),count,sum,total,fill,copy);
        }
    }
}
