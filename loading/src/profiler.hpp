#pragma once
#include "dstfast.hpp"
#include <atomic>

// Private loadprof API. Never persists cache contents. Polls run on the
// calling thread, so no sampler can outlive a LuaJIT-loaded module.
namespace dst768513::profile {
const HostV2* init(const HostV2*) noexcept;
void bind_vm(lua_State*, const Lua51*, Log) noexcept;
void unbind_vm(lua_State*) noexcept;
int tail_note(lua_State*) noexcept;
void path_check(const wchar_t* requested, const wchar_t* actual, unsigned long error) noexcept;

namespace detail {
inline std::atomic<bool> enabled{false};
void checkpoint() noexcept;
void count(uint32_t bytes, bool hit, bool failed, bool fallback) noexcept;
void archive(const char* name) noexcept;
}
inline bool active() noexcept { return detail::enabled.load(std::memory_order_acquire); }
inline void poll() noexcept { if(active())detail::checkpoint(); }
inline void prefetch(const char* file) noexcept { if(active())detail::archive(file); }
inline void decoded(uint32_t n,bool from_memory) noexcept {
    if(active())detail::count(n,from_memory,false,false);
}
inline void fallback() noexcept { if(active())detail::count(0,false,false,true); }
inline void failed() noexcept { if(active())detail::count(0,false,true,false); }
void request(const char* file,uint32_t crc,uint32_t packed,uint32_t bytes,uint32_t offset) noexcept;
}
