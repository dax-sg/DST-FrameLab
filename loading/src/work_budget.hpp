#pragma once
#include "options.hpp"
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace dst768513::work {
// The pack, animation queue and catalog used to start independent pools.
// Bound concurrent background reads/decodes across phases. Waiters do not
// hold the queue or Lua locks. The game never needs a permit to consume data.
struct Budget {
    std::mutex mu;
    std::condition_variable available;
    unsigned limit,active=0,peak=0;
    Budget():limit(std::clamp(setting("DSTFAST_WORKERS",3,8),1u,
          std::clamp(std::thread::hardware_concurrency()/2,1u,8u))){}
};
inline Budget& budget(){static auto* b=new Budget;return *b;}
class Lease {
    Budget& b;
public:
    Lease():b(budget()){
        std::unique_lock guard(b.mu);
        b.available.wait(guard,[&]{return b.active<b.limit;});
        b.peak=std::max(b.peak,++b.active);
    }
    Lease(const Lease&)=delete;
    ~Lease(){
        {std::lock_guard guard(b.mu);--b.active;}
        b.available.notify_one();
    }
};
inline std::string counters(){
    auto& b=budget();
    std::lock_guard guard(b.mu);
    return " prefetch_limit="+std::to_string(b.limit)+" prefetch_peak="+std::to_string(b.peak);
}
}
