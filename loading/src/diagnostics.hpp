#pragma once
#include <atomic>
#include <string>
namespace dst768513::diagnostics {
// Accessed only on explicit request. No user names, server addresses, source,
// raw shader data or Lua values are retained by these counters.
using Detail=std::string(*)();
inline std::atomic<Detail> streams{},graphics{},animation{},hints{};
inline std::atomic<unsigned> features{};
inline std::string current(){
    std::string message=" features="+std::to_string(features.load());
    if(auto fn=streams.load())message+=fn();
    if(auto fn=graphics.load())message+=fn();
    if(auto fn=animation.load())message+=fn();
    if(auto fn=hints.load())message+=fn();
    return message;
}
}
