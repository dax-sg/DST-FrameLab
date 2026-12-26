#pragma once
#include "stream.hpp"
#include <cstdint>
#include <memory>
#include <string_view>

// All VM calls run on their owning thread. The I/O lane receives only paths,
// immutable bytes and a cancellation flag. It never has access to a lua_State.
namespace dst768513::catalog {
struct Snapshot {
    uint64_t epoch{},roots{},learned{},replayed{},sources{},packed{},sourceHits{},lateReads{},
             textureHints{},hintBytes{},animationJobs{},animationHits{},verified{},promoted{},
             changed{},bypassed{},failed{},bytes{},budget{},unique{},refused{},prepared{},consumed{},direct{},invalidated{},rebinds{},retainedSources{},priorityJobs{};
    bool busy{};
};
struct Source {
    std::shared_ptr<const std::string> text;
    std::string token,digest;
    bool archive{};
};
using View=std::string_view;
void bind(const std::filesystem::path& data,Log log,bool assets=true);
bool select(View role,View roster);
std::string qualify(View path,View manifest,View relative);
Source source(View path,bool allowDirect);
void observe(View key);
bool consume(const Member&,const unsigned char*,unsigned char*) noexcept;
void suspend_vm() noexcept;
void retire() noexcept;
bool idle() noexcept;
Snapshot stats();
void report(const char* stage);
void mark(char tag);
std::string counters();
std::string next();
unsigned dynamic_mb(unsigned total);
}

