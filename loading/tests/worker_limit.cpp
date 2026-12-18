#include "work_budget.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
using namespace dst768513;
int main(){
    auto& budget=work::budget();
    std::atomic<unsigned> tasks{0},running{0},failed{0};
    {
        std::array<std::jthread,12> threads;
        for(auto& thread:threads)thread=std::jthread([&]{
            for(int i=0;i<24;++i){
                work::Lease lane;
                if(++running>budget.limit)++failed;
                std::this_thread::yield();
                if(!(i%12))std::this_thread::sleep_for(std::chrono::milliseconds(1));
                --running;++tasks;
            }
        });
    }
    std::printf("work limit=%u peak=%u completed=%u\n",budget.limit,budget.peak,tasks.load());
    return !(budget.peak&&budget.peak<=budget.limit&&budget.active==0&&!running&&!failed&&tasks==288);
}
