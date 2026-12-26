#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
struct ZipCache;
namespace fl8 {
// VM-owner-only transition. dst_zip_open's public API never invokes it.
// No Lua objects are held by either the resident bundle or its read guards.
struct Folded {
    uint64_t unmapped=0, decoded=0, retained=0, entries=0, decommitted=0;
};
struct ScriptRead {
    std::unique_ptr<unsigned char[]> copy;
    ScriptRead()=default;
    ScriptRead(const ScriptRead&)=delete;
    ScriptRead& operator=(const ScriptRead&)=delete;
    ~ScriptRead();
    const char* get(ZipCache*,std::string_view,size_t&,const char*&,unsigned,unsigned&);
private:
    ZipCache* owner=nullptr;
};
// Requires exclusive ownership after the preload slot was consumed on the
// game VM thread. Reentrant reads block the transition, never wait on Lua.
Folded fold_sources(ZipCache*) noexcept;
}
