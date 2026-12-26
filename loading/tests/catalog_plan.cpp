// Isolate the exact post-copy hint path used by production decoders.
#include "catalog_plan.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <future>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"plan line %d\n",__LINE__);return 2;}}while(0)
int main(){
    using namespace dst768513::catalog;
    Plan plan;
    const std::string key="cached/anim/tree.zip";
    std::atomic_bool noted=false;
    std::unique_lock writer(plan.mu);
    auto reader=std::async(std::launch::async,[&]{plan.noteHit(key,noted);});
    const auto s=reader.wait_for(std::chrono::seconds(3));
    writer.unlock();reader.get();
    CHECK(s==std::future_status::ready&&!noted&&plan.order.empty());
    // The missed observation is eventually recorded once; the decoder
    // must never sleep or duplicate a name when hits race each other.
    std::vector<std::jthread> threads;
    for(int t=0;t<8;t++)threads.emplace_back([&]{
        for(int i=0;i<10000;i++)plan.noteHit(key,noted);
    });
    threads.clear();plan.noteHit(key,noted);
    CHECK(noted&&plan.order.size()==1&&plan.seen.size()==1&&plan.nameBytes==key.size());
    for(size_t i=0;i<maxLearn+20;i++)plan.learn("script/"+std::to_string(i));
    CHECK(plan.order.size()==maxLearn&&plan.seen.size()==maxLearn);
    Plan bytes;
    bytes.learn(std::string(256*1024+1,'a'));
    CHECK(bytes.order.empty());
    bytes.learn(std::string(256*1024,'b'));bytes.learn("late");
    CHECK(bytes.order.size()==1&&bytes.nameBytes==256*1024);
    std::puts("PASS blocked planner, 80000 concurrent notes, both bounded limits");
}
