#pragma once
#include "session.hpp"
#include <array>
#include <bitset>
#include <numeric>
#include <libdeflate.h>
namespace dst768513 {
// Stable IDs come from the compiled metadata. No filesystem paths, resource
// bytes, pointers or lengths are accepted from another process.
template<size_t N>struct Schedule {
    static_assert(N<=maxMembers);
    using Plan=std::array<uint16_t,N>;
    Plan order{},rank{},nextPlan{},observed{};
    std::bitset<N> seen;
    size_t used=0,changed=0,cycles=0;
    uint32_t fingerprint=0;
    bool restored=false,ready=false;
    Schedule(){
        std::iota(order.begin(),order.end(),uint16_t(0));
        rank=order;
    }
    static bool valid(const Plan& p){
        std::bitset<N> unique;
        for(auto id:p){
            if(id>=N||unique[id])return false;
            unique.set(id);
        }
        return true;
    }
    void activate(){
        if(ready){
            order=nextPlan;
            for(size_t i=0;i<N;++i)rank[order[i]]=uint16_t(i);
        }
        seen.reset();used=0;ready=false;
    }
    bool restore(SessionView* m){
        if(!m||m->n!=N||m->plan_id!=fingerprint)return false;
        std::memcpy(nextPlan.data(),m->order,sizeof(nextPlan));
        if(m->checksum!=libdeflate_crc32(0,nextPlan.data(),sizeof(nextPlan))||!valid(nextPlan))return false;
        restored=ready=true;activate();
        return true;
    }
    void visit(size_t id){
        if(id<N&&!seen[id]){
            observed[used++]=uint16_t(id);
            seen.set(id);
        }
    }
    // Keep slots for assets not seen in this run. Only reorder members actually
    // observed, and keep the current worker schedule immutable until they stop.
    bool learn(SessionView* m){
        if(ready||used<2)return false;
        size_t j=0;
        changed=0;
        nextPlan=order;
        for(size_t i=0;i<N;++i){
            if(seen[order[i]])nextPlan[i]=observed[j++];
            if(nextPlan[i]!=order[i])++changed;
        }
        if(j!=used||!valid(nextPlan))return false;
        ready=true;++cycles;
        if(m){
            m->n=0;
            m->plan_id=fingerprint;
            std::memcpy(m->order,nextPlan.data(),sizeof(nextPlan));
            m->checksum=libdeflate_crc32(0,nextPlan.data(),sizeof(nextPlan));
            m->n=N;
        }
        return true;
    }
};
}
