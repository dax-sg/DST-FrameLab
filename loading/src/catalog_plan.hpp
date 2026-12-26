#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace dst768513::catalog {
inline constexpr size_t maxLearn=2048;
struct Plan {
    std::mutex mu;
    std::string scope;
    std::vector<std::string> order;
    std::unordered_set<std::string> seen;
    size_t nameBytes=0;

    // Request paths may be learned by the owner. A decoder has already
    // verified and written its output; it must not wait behind a snapshot
    // or VM rollover solely to learn a name, or fail after writing it.
    void learn(const std::string& k) {
        std::lock_guard guard(mu);
        record(k);
    }
    void noteHit(const std::string& k,std::atomic<bool>& noted) noexcept try {
        if(noted.load(std::memory_order_relaxed))return;
        std::unique_lock guard(mu,std::try_to_lock);
        if(!guard.owns_lock())return; // retry on a future hit
        record(k);
        noted.store(true,std::memory_order_relaxed);
    }catch(...){} // Optional history must not change the decoder result.
private:
    void record(const std::string& k){
        if(order.size()>=maxLearn||k.size()>256*1024-nameBytes)return;
        auto [it,added]=seen.insert(k);
        if(!added)return;
        try{order.push_back(k);}
        catch(...){seen.erase(it);throw;}
        nameBytes+=k.size();
    }
};
} // namespace dst768513::catalog
