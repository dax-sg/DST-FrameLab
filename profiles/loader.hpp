#pragma once
#include "../loading/src/build_select.hpp"
#include <cstdint>
namespace flprofile {
// One set of RVAs per identified client. These are never used by the public loader.
struct Loader {
    std::uintptr_t rdata;
    std::uintptr_t rdata_length;
    std::uintptr_t libraries;
    std::uintptr_t reset;
    std::uintptr_t pushlstring;
    std::uintptr_t gettop;
    std::uintptr_t settop;
    std::uintptr_t loadbuffer;
    std::uintptr_t pcall;
    std::uintptr_t tolstring;
    std::uintptr_t pushcclosure;
    std::uintptr_t pushstring;
    std::uintptr_t flush;
    std::uintptr_t roads;
    std::uintptr_t release_buffer;
    std::uintptr_t destroy;
    std::uintptr_t dispose;
    std::uintptr_t reset_error;
    std::uintptr_t long_paths;
    std::uintptr_t allocate;
    std::uintptr_t discard;
    std::uintptr_t fill_a;
    std::uintptr_t fill_b;
    std::uintptr_t fill_c;
    std::uintptr_t zip_read;
    std::uintptr_t audio_update;
    std::uintptr_t append;
};
#include "765779/loader.inc"
#include "768513/loader.inc"
#include "768736/loader.inc"
#include "768999/loader.inc"
inline const Loader& loader() noexcept {
    static constexpr Loader disabled{};
    switch(fl_current_build()){
#define FL_BUILD(id) case id:return loader_##id;
#include "variants.def"
#undef FL_BUILD
    default:return disabled;
    }
}
}
