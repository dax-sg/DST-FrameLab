#pragma once
#include "options.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
namespace dst768513::work {
// This is an admission queue for existing workers, not another thread pool.
// No game-frame polling. A reader that consumes ready data never takes a lane.
enum class Kind : unsigned { Scripts, Catalog, Animation, Hints, Count };
struct Waiter {
    Kind kind;
    Waiter* next=nullptr;
    std::condition_variable* signal=nullptr;
};
struct Stats { uint64_t grants=0, waits=0, micros=0, cancelled=0; };
using Clock=std::chrono::steady_clock;
struct Usage {
    uint64_t lockSlow=0,lockNs=0,admissions=0;
    uint64_t occupiedNs=0,spanNs=0,signalled=0;
    unsigned limit=0,active=0,peak=0,queued=0;
};
struct Budget {
    std::mutex mu;
    Usage usage;
    Clock::time_point previous{};
    // Only the owner of mu changes these integrals. A fully idle gap is
    // outside the utilization denominator. Lease time includes I/O, not CPU.
    void account() noexcept {
        auto now=Clock::now();
        if(active) {
            auto dt=std::chrono::duration_cast<std::chrono::nanoseconds>(now-previous).count();
            usage.spanNs+=dt;
            usage.occupiedNs+=dt*active;
        }
        previous=now;
    }
    void enter(std::unique_lock<std::mutex>& lock) {
        if(!lock.try_lock()) {
            const auto before=Clock::now();
            lock.lock();
            ++usage.lockSlow;
            usage.lockNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-before).count();
        }
        ++usage.admissions;
    }
    // Waiter storage belongs to each waiting stack. Notify under mu so
    // no released waiter can destroy its signal before notify_one().
    void signal_next() noexcept {
        if(head && active<limit){
            ++usage.signalled;
            front()->signal->notify_one();
        }
    }
    unsigned limit,active=0,peak=0,queued=0,maxQueued=0,bypass=0;
    Waiter *head=nullptr,*tail=nullptr;
    std::array<Stats,unsigned(Kind::Count)> stats{};
    Budget():limit(std::clamp(setting("DSTFAST_WORKERS",3,8),1u,
          std::clamp(std::thread::hardware_concurrency()/2,1u,8u))){}
    // Methods below always run under mu. Waiters live on the waiting stack.
    void push(Waiter& w) noexcept {
        if(tail)tail->next=&w; else head=&w;
        tail=&w;
        maxQueued=std::max(maxQueued,++queued);
    }
    Waiter* front() const noexcept {
        // At most three urgent script batches may bypass the oldest waiter.
        if(bypass<3) for(auto* q=head;q;q=q->next)
            if(q->kind==Kind::Scripts)return q;
        return head;
    }
    void pop(Waiter& w,bool granted=true) noexcept {
        Waiter* prev=nullptr;
        for(auto* q=head;q && q!=&w;q=q->next)prev=q;
        if(prev){prev->next=w.next;if(granted)++bypass;}
        else{head=w.next;if(granted||!head)bypass=0;}
        if(tail==&w)tail=prev;
        --queued;
    }
};
inline Budget& budget(){static auto* b=new Budget;return *b;}
// Publish cancellation first. Synchronize with the waiter's predicate
// before notifying, including the narrow window before wait() unlocks.
// Predicates may read atomics only: never enter the owner lock from mu.
inline void wake_cancelled() noexcept {
    auto& b=budget();
    std::lock_guard guard(b.mu);
    for(auto* q=b.head;q;q=q->next)q->signal->notify_one();
}
class Lease {
    Budget& b;
    bool held=false;
public:
    explicit Lease(Kind k=Kind::Catalog):Lease(k,[]() noexcept{return true;}){}
    template<class Wanted>
    Lease(Kind k,Wanted wanted):b(budget()){
        static_assert(noexcept(wanted()));
        std::unique_lock guard(b.mu,std::defer_lock);
        b.enter(guard);
        auto& s=b.stats[unsigned(k)];
        if(!wanted()){++s.cancelled;return;}
        if(b.head || b.active>=b.limit){
            std::condition_variable signal;
            const auto start=Clock::now();
            Waiter w{k,nullptr,&signal};
            b.push(w);
            try {
                signal.wait(guard,[&]{
                    return !wanted()||(b.active<b.limit && b.front()==&w);
                });
            }catch(...){
                b.pop(w,false);
                b.signal_next();
                throw;
            }
            const bool valid=wanted();
            b.pop(w,valid);
            ++s.waits;
            s.micros+=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
            if(!valid){
                ++s.cancelled;
                b.signal_next();
                return;
            }
        }
        held=true;
        b.account();
        ++s.grants;
        b.peak=std::max(b.peak,++b.active);
        b.signal_next();
    }
    Lease(const Lease&)=delete;
    Lease& operator=(const Lease&)=delete;
    explicit operator bool() const noexcept{return held;}
    ~Lease(){
        if(!held)return;
        std::unique_lock guard(b.mu,std::defer_lock);
        b.enter(guard);
        b.account();
        --b.active;
        b.signal_next();
    }
};
struct Snapshot {
    Usage usage;
    std::array<Stats,unsigned(Kind::Count)> groups;
};
inline Snapshot snapshot() {
    auto& b=budget();
    std::lock_guard guard(b.mu);
    if(b.active)b.account();
    Usage copy=b.usage;
    copy.limit=b.limit;copy.active=b.active;copy.peak=b.peak;copy.queued=b.maxQueued;
    return {copy,b.stats};
}
inline std::string counters(){
    auto data=snapshot();
    const auto& stats=data.groups;
    const auto& u=data.usage;
    std::string s=" prefetch_limit="+std::to_string(u.limit)+" prefetch_peak="+std::to_string(u.peak)
        +" queue_peak="+std::to_string(u.queued)+" lane_lock_slow="+std::to_string(u.lockSlow)
        +" lane_lock_ns="+std::to_string(u.lockNs)+" occupied_ns="+std::to_string(u.occupiedNs)
        +" span_ns="+std::to_string(u.spanNs);
    constexpr const char* names[]={"script","catalog","anim","hints"};
    for(unsigned i=0;i<stats.size();++i)if(stats[i].grants||stats[i].cancelled)
        s+=" "+std::string(names[i])+"_jobs="+std::to_string(stats[i].grants)
         +" "+names[i]+"_wait_us="+std::to_string(stats[i].micros)
         +" "+names[i]+"_cancelled="+std::to_string(stats[i].cancelled);
    return s;
}
}
