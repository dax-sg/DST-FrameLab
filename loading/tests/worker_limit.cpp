#include "work_budget.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>
#include <thread>
using namespace dst768513;
int main(){
    auto& budget=work::budget();
    using work::Kind;
    // All six arrive before the next slot opens. Prove the bypass bound
    // deterministically, without assuming any particular OS thread order.
    work::Waiter q[]={{Kind::Hints},{Kind::Animation},{Kind::Scripts},
                      {Kind::Scripts},{Kind::Scripts},{Kind::Scripts}};
    for(auto& w:q)budget.push(w);
    for(auto index:{2,3,4,0,5,1}){
        if(budget.front()!=q+index)return 2;
        budget.pop(q[index]);
    }
    if(budget.queued||budget.head||budget.tail||budget.bypass)return 3;
    std::atomic<unsigned> tasks{0},running{0},failed{0};
    {
        std::array<std::jthread,12> threads;
        for(auto& thread:threads)thread=std::jthread([&]{
            for(int i=0;i<24;++i){
                work::Lease lane(static_cast<Kind>(i%4));
                if(++running>budget.limit)++failed;
                std::this_thread::yield();
                if(!(i%12))std::this_thread::sleep_for(std::chrono::milliseconds(1));
                --running;++tasks;
            }
        });
    }
    for(auto s:budget.stats)if(s.grants!=72)return 4;
    if(budget.queued||budget.head||budget.tail)return 5;
    // Retiring a VM must not require a ticket, even if all slots stay occupied.
    {
        using namespace std::chrono_literals;
        std::vector<std::unique_ptr<work::Lease>> holds;
        for(unsigned i=0;i<budget.limit;++i)holds.push_back(std::make_unique<work::Lease>(Kind::Scripts));
        std::atomic<bool> wanted{true},finished{false};
        std::jthread retired([&]{
            work::Lease old(Kind::Animation,[&]() noexcept{return wanted.load();});
            if(old)++failed;
            finished=true;
        });
        auto until=std::chrono::steady_clock::now()+2s;
        bool waiting=false;
        do{
            {std::lock_guard l(budget.mu);waiting=budget.queued==1;}
            if(!waiting)std::this_thread::yield();
        }while(!waiting&&std::chrono::steady_clock::now()<until);
        wanted=false;work::wake_cancelled();
        until=std::chrono::steady_clock::now()+2s;
        while(!finished&&std::chrono::steady_clock::now()<until)std::this_thread::yield();
        bool cancelled=finished.load();
        holds.clear();retired.join();
        if(!waiting||!cancelled||budget.head||budget.tail||budget.queued||
           budget.active||budget.stats[unsigned(Kind::Animation)].cancelled!=1)return 6;
        work::Lease stopped(Kind::Catalog,[]() noexcept{return false;});
        work::Lease next(Kind::Catalog);
        if(stopped||!next||budget.active!=1)return 7;
        std::puts("PASS saturated cancellation, no stale grants and immediate reuse");
    }
    std::printf("work limit=%u peak=%u completed=%u\n",budget.limit,budget.peak,tasks.load());
    return !(budget.peak&&budget.peak<=budget.limit&&budget.active==0&&!running&&!failed&&tasks==288);
}
