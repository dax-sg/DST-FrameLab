#pragma once
#include "resources.hpp"
#include <atomic>
#include <algorithm>
#include <array>
#include <mutex>
#include <cstdint>
namespace dst768513 {
class TexturePool {
    using Byte=unsigned char;
    static constexpr size_t mib=1u<<20,minimum=2048,large=64u<<10,maximum=16*mib;
    static constexpr size_t smallSlots=6,totalSlots=smallSlots+12;
    struct Block { Byte* p{};size_t n{};bool busy{};uint64_t epoch{}; };
    std::array<Block,totalSlots> blocks{};
    std::mutex mu;
    uint64_t epoch=0;
    std::atomic<size_t> limit{},used{};
    static size_t round(size_t n){
        size_t cap=minimum;
        while(cap<n)cap*=2;
        return cap;
    }
public:
    std::atomic<uint64_t> hits{},smallHits{},retained{},trimmed{},peak{},overflow{};
    ~TexturePool(){fl8::drop(fl8::Texture,used.load());}
    size_t bytes()const{return used.load();}
    size_t cap()const{return limit.load();}
    static size_t available(uint64_t free){
        return free<(2ull<<30)?0:free<(4ull<<30)?8*mib:free<(8ull<<30)?24*mib:48*mib;
    }
    template<class Free>void trim(size_t value,Free drop){
        std::array<Block,totalSlots> reclaim{};
        size_t count=0;
        {
            std::lock_guard guard(mu);
            // In-use buffers retain their owner's generation across a rapid
            // trim(0) -> trim(high). Never reuse them in the following VM.
            if(!value)++epoch;
            limit=std::min(value,48*mib);
            while(used>limit){
                Block* largest=nullptr;
                for(auto& b:blocks)if(b.p&&!b.busy&&(!largest||b.n>largest->n))largest=&b;
                if(!largest)break;
                fl8::drop(fl8::Texture,largest->n);
                reclaim[count++]=*largest;used-=largest->n;--retained;++trimmed;*largest={};
            }
        }
        for(size_t i=0;i<count;++i)drop(reclaim[i].p,reclaim[i].n);
    }
    // Original allocator calls take place outside our lock. Only exact
    // address/capacity pairs registered here may ever be kept.
    template<class Alloc>Byte* acquire(size_t& n,Alloc make){
        if(n<minimum||n>maximum||!limit.load())return make(n);
        const size_t target=round(n);
        // Keep smaller atlas and build vectors out of the large texture slots.
        // All sizes share the same total pressure limit and shutdown trimming.
        const bool small=target<large;
        const size_t first=small?0:smallSlots, last=small?smallSlots:totalSlots;
        bool room=false;
        uint64_t owner;
        {
            std::lock_guard guard(mu);
            owner=epoch;
            Block* best=nullptr;
            for(size_t i=first;i<last;++i){
                auto& b=blocks[i];
                if(!b.p)room=true;
                else if(!b.busy&&b.n>=n&&b.n<=2*target&&(!best||b.n<best->n))best=&b;
            }
            if(best&&used<=limit){
                best->busy=true;n=best->n;++hits;
                if(small)++smallHits;
                return best->p;
            }
            room=room&&used+target<=limit;
        }
        if(!room){++overflow;return make(n);}
        Byte* p=nullptr;
        try{p=make(target);}catch(...){if(target==n)throw;}
        if(!p)return target!=n?make(n):nullptr;
        n=target;
        std::lock_guard guard(mu);
        if(owner==epoch&&used+n<=limit){
            for(size_t i=first;i<last;++i)if(!blocks[i].p){
                fl8::add(fl8::Texture,n);
                blocks[i]={p,n,true,owner};++retained;used+=n;peak=std::max<uint64_t>(peak,used);return p;
            }
        }
        // A competing allocation or pressure event took the slot. Ownership
        // stays with the caller and release goes straight to the game.
        ++overflow;
        return p;
    }
    bool release(Byte* p,size_t n){
        if(!p||!used)return false;
        std::lock_guard guard(mu);
        // A capacity mismatch (including a change of size class) must
        // remove the record before the original allocator frees p. Only
        // the pointer identifies the slot. Never retain an ambiguous free.
        for(auto& b:blocks){
            if(b.p!=p)continue;
            if(!b.busy||n!=b.n||b.epoch!=epoch||used>limit){
                fl8::drop(fl8::Texture,b.n);
                used-=b.n;--retained;b={};++trimmed;return false;
            }
            b.busy=false;return true;
        }
        return false;
    }
};
}
