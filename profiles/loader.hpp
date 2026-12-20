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
inline constexpr Loader loader_765779{
    0x4ba000, // rdata
    0xeff4f, // rdata_length
    0x2bb90, // libraries
    0x2f790, // reset
    0x4833c0, // pushlstring
    0x482c80, // gettop
    0x482c90, // settop
    0x484ee0, // loadbuffer
    0x483c60, // pcall
    0x483130, // tolstring
    0x483530, // pushcclosure
    0x483430, // pushstring
    0x124530, // flush
    0x3d880, // roads
    0x1cc90, // release_buffer
    0x13cb50, // destroy
    0x185880, // dispose
    0x4893f0, // reset_error
    0x4ba0c8, // long_paths
    0x4ba6a8, // allocate
    0x4ba6c0, // discard
    0xeb400, // fill_a
    0x1ada98, // fill_b
    0xfcb3, // fill_c
    0x394f40, // zip_read
    0x167fd0, // audio_update
    0xec70, // append
};
inline constexpr Loader loader_768513{
    0x4bf000, // rdata
    0xf0fcf, // rdata_length
    0x2bb50, // libraries
    0x2fa10, // reset
    0x488620, // pushlstring
    0x487ee0, // gettop
    0x487ef0, // settop
    0x48a140, // loadbuffer
    0x488ec0, // pcall
    0x488390, // tolstring
    0x488790, // pushcclosure
    0x488690, // pushstring
    0x128590, // flush
    0x3e7d0, // roads
    0x1ca60, // release_buffer
    0x140590, // destroy
    0x188e20, // dispose
    0x48e5f0, // reset_error
    0x4bf0b8, // long_paths
    0x4bf6b8, // allocate
    0x4bf6d0, // discard
    0xf7890, // fill_a
    0x1b0b48, // fill_b
    0xf6d3, // fill_c
    0x398d10, // zip_read
    0x16b6c0, // audio_update
    0xe4f0, // append
};
inline constexpr Loader loader_768736{
    0x4bf000, // rdata
    0xf0fcf, // rdata_length
    0x2bb30, // libraries
    0x2f9f0, // reset
    0x488600, // pushlstring
    0x487ec0, // gettop
    0x487ed0, // settop
    0x48a120, // loadbuffer
    0x488ea0, // pcall
    0x488370, // tolstring
    0x488770, // pushcclosure
    0x488670, // pushstring
    0x1285a0, // flush
    0x3e7b0, // roads
    0x1ca50, // release_buffer
    0x1405a0, // destroy
    0x188e50, // dispose
    0x48e5d0, // reset_error
    0x4bf0b8, // long_paths
    0x4bf6b8, // allocate
    0x4bf6d0, // discard
    0xf7890, // fill_a
    0x1b0b68, // fill_b
    0xf6c3, // fill_c
    0x398d10, // zip_read
    0x16b6d0, // audio_update
    0xe4e0, // append
};
inline const Loader& loader() noexcept {
    static constexpr Loader disabled{};
    switch(fl_current_build()){
    case 765779:return loader_765779;
    case 768513:return loader_768513;
    case 768736:return loader_768736;
    default:return disabled;
    }
}
}
