#pragma once
#include <libdeflate.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>
#include <array>

// Small, bounded buffers only for the duration of one synchronous read.
// The game's inflater always owns its history, seek state, and end marker.
namespace dst768513::segments {
using Byte=unsigned char;
using U32=uint32_t;
constexpr U32 window=256u<<10;
struct Buffer {
    std::atomic<bool> held{};
    alignas(64) Byte data[window]{};
};
struct Lease {
    Buffer* buf=nullptr;
    Lease(){
        static std::array<Buffer,4> buffers{};
        for(auto& b:buffers){
            bool idle=false;
            if(b.held.compare_exchange_strong(idle,true)){buf=&b;break;}
        }
    }
    Lease(const Lease&)=delete;
    ~Lease(){if(buf)buf->held=false;}
};
struct Counts { std::atomic<uint64_t> stored{},deflate{},bytes{},rewound{},failed{}; };
template<class Entry>
bool valid(const Entry& z,Byte* out,U32 n){
    return n&&out&&z.block&&z.read&&z.seek&&!z.raw&&z.inLeft&&z.outLeft&&
        !z.availIn&&uint64_t(z.offset)+z.base+z.inLeft<=UINT32_MAX&&
        uint64_t(z.totalOut)+z.outLeft<=UINT32_MAX;
}
template<class Entry>
int stored(Entry& z,Byte* out,U32 n,Counts& s){
    if(!valid(z,out,n)||z.method!=0||z.inLeft!=z.outLeft)return -1;
    n=std::min(z.outLeft,n);
    if(n>96u<<20||z.seek(z.context,z.file,z.base+z.offset,0)||
       z.read(z.context,z.file,out,n)!=n){++s.failed;return -1;}
    const auto crc=libdeflate_crc32(z.runningCRC,out,n);
    // Never commit a failed end check. A retry goes back to the original
    // entry offset, including when previous segments were already returned.
    if(n==z.outLeft&&crc!=z.expectedCRC){++s.failed;return -1;}
    z.runningCRC=crc;z.offset+=n;z.inLeft-=n;z.outLeft-=n;
    z.totalOut+=n;z.nextOut=out+n;z.availOut=0;
    ++s.stored;s.bytes+=n;
    return int(n);
}
template<class Entry>
class Input {
    Entry& z;
    Byte* data;
    U32 length;
    Counts& counters;
public:
    Input(Entry& stream,Byte* p,U32 n,Counts& s):z(stream),data(p),length(n),counters(s){
        z.nextIn=data;z.availIn=n;z.offset+=n;z.inLeft-=n;
    }
    ~Input(){
        // Once stock has already refilled its own buffer it is independent
        // of the lease. Otherwise push back any bytes it did not consume.
        const auto a=reinterpret_cast<uintptr_t>(data);
        const auto b=reinterpret_cast<uintptr_t>(z.nextIn);
        if(b>=a&&b-a<=length){
            const U32 left=std::min(z.availIn,length);
            z.inLeft+=left;z.offset-=left;z.availIn=0;z.nextIn=z.block;
            counters.rewound+=left;
        }
    }
    Input(const Input&)=delete;
};
template<class Entry,class Read>
int deflate(Entry& z,Byte* out,U32 n,Counts& s,Read original){
    if(!valid(z,out,n)||z.method!=8||n<32768||z.inLeft<32768)return original();
    Lease lease;
    if(!lease.buf)return original();
    auto* data=lease.buf->data;
    const U32 amount=std::min({z.inLeft,window,n});
    if(z.seek(z.context,z.file,z.base+z.offset,0)||z.read(z.context,z.file,data,amount)!=amount){
        ++s.failed;return original();
    }
    Input<Entry> input(z,data,amount,s);
    auto rc=original();
    ++s.deflate;
    if(rc>0)s.bytes+=U32(rc);else if(rc<0)++s.failed;
    return rc;
}
}
