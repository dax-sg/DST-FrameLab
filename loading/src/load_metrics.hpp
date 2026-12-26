#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
namespace fl8 {
enum Phase { Warm, Join, Transfer, Assets, Bind, Detect, PhaseCount };
struct Metric { std::atomic<double> ms{0}; std::atomic<unsigned> calls{0}; std::atomic<int> status{0}; };
inline std::array<Metric,PhaseCount> metrics{};
struct Timer {
    using Clock=std::chrono::steady_clock;
    Metric &sample;
    Clock::time_point begin=Clock::now();
    int status=-1;
    explicit Timer(Phase id):sample(metrics[id]){}
    Timer(const Timer&)=delete;
    void result(int code){status=code;} // 2 = already primed / busy, -2 = unsupported layout
    void done(bool ok){status=ok ? 1 : -1;}
    ~Timer() {
        sample.ms+=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        ++sample.calls;
        sample.status=status;
    }
};
inline double read(int key) noexcept {
    if (key<0 || key>=PhaseCount*3) return -1;
    auto &s=metrics[key/3];
    return key%3==0 ? s.status.load() : key%3==1 ? s.ms.load() : s.calls.load();
}
}
