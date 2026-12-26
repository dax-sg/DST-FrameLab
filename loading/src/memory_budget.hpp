#pragma once
#include <algorithm>
#include <cstdint>
namespace dst768513::ram_budget {
// MiB. Scripts, the base archive and the optional asset window have
// distinct limits. The two media consumers divide one window.
inline constexpr uint64_t baseArchive=64ull<<20;
constexpr unsigned dynamicMB(unsigned window, bool enabled){
    return enabled ? std::min(96u,window/4) : 0;
}
struct Budget { unsigned scripts, catalog, animation; };
constexpr Budget split(uint64_t free, unsigned requested, bool enabled, bool dynamic){
    unsigned limit=free<2304?0:free<4096?64:free<8192?128:free<12288?256:512;
    auto window=enabled?std::min(requested,limit):0;
    auto reserved=dynamicMB(window,dynamic);
    return {free<1024?0u:free<3072?4u:free<6144?12u:32u,reserved,window-reserved};
}
}
