#pragma once
#include <atomic>
#include <algorithm>
#include <array>
#include <mutex>
#include <cstdint>
namespace dst768513 {
class TexturePool {
    using Byte=unsigned char;
    static constexpr size_t mib=1u<<20,minimum=64u<<10,maximum=16*mib;
    struct Block { Byte* p{};size_t n{};bool busy{}; };
    std::array<Block,12> blocks{};
    std::mutex mu;
    std::atomic<size_t> limit{},used{};
    static size_t round(size_t n){
        size_t cap=minimum;
        while(cap<n)cap*=2;
        return cap;
    }
public:
    std::atomic<uint64_t> hits{},retained{},trimmed{},peak{},overflow{};
    size_t bytes()const{return used.load();}
    size_t cap()const{return limit.load();}
    static size_t available(uint64_t free){
        return free<(2ull<<30)?0:free<(4ull<<30)?8*mib:free<(8ull<<30)?24*mib:48*mib;
    }
    template<class Free>void trim(size_t value,Free drop){
        std::array<Block,12> reclaim{};
        size_t count=0;
        {
            std::lock_guard guard(mu);
            limit=std::min(value,48*mib);
            while(used>limit){
                Block* largest=nullptr;
                for(auto& b:blocks)if(b.p&&!b.busy&&(!largest||b.n>largest->n))largest=&b;
                if(!largest)break;
                reclaim[count++]=*largest;used-=largest->n;--retained;++trimmed;*largest={};
            }
        }
        for(size_t i=0;i<count;++i)drop(reclaim[i].p,reclaim[i].n);
    }
    // Original allocator calls take place outside our lock. Only exact
    // address/capacity pairs registered here may ever be kept.
    template<class Alloc>Byte* acquire(size_t& n,Alloc make){
        if(n<minimum||n>maximum||!limit.load())return make(n);
        size_t target=round(n);
        bool room=false;
        {
            std::lock_guard guard(mu);
            Block* best=nullptr;
            for(auto& b:blocks){
                if(!b.p)room=true;
                else if(!b.busy&&b.n>=n&&b.n<=2*target&&(!best||b.n<best->n))best=&b;
            }
            if(best&&used<=limit){best->busy=true;n=best->n;++hits;return best->p;}
            room=room&&used+target<=limit;
        }
        if(!room){++overflow;return make(n);}
        Byte* p=nullptr;
        try{p=make(target);}catch(...){if(target==n)throw;}
        if(!p)return target!=n?make(n):nullptr;
        n=target;
        std::lock_guard guard(mu);
        if(used+n<=limit){
            for(auto& b:blocks)if(!b.p){
                b={p,n,true};++retained;used+=n;peak=std::max<uint64_t>(peak,used);return p;
            }
        }
        // A competing allocation or pressure event took the slot. Ownership
        // stays with the caller and release goes straight to the game.
        ++overflow;
        return p;
    }
    bool release(Byte* p,size_t n){
        if(!p||!used||n<minimum||n>maximum||(n&(n-1)))return false;
        std::lock_guard guard(mu);
        for(auto& b:blocks)if(b.p==p&&b.busy){
            if(n!=b.n||used>limit){
                used-=b.n;--retained;b={};++trimmed;return false;
            }
            b.busy=false;return true;
        }
        return false;
    }
};
}
