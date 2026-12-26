#pragma once
/* Features with narrower coverage than the native profile itself.
   Unknown executable, public loader, or unreviewed data -> no capability. */
#define FL_CAP_NAMES 1
#define FL_CAP_SHARDS 2
#define FL_CAP_ASSET_PATCH 4
#define FL_CAPS_765779 0
#define FL_CAPS_768513 0
#define FL_CAPS_768736 (FL_CAP_NAMES|FL_CAP_SHARDS|FL_CAP_ASSET_PATCH)
#define FL_CAPS_768999 (FL_CAP_NAMES|FL_CAP_SHARDS|FL_CAP_ASSET_PATCH)
#define FL_CAPS_JOIN_(id) FL_CAPS_##id
#define FL_CAPS(id) FL_CAPS_JOIN_(id)
#ifdef __cplusplus
namespace flprofile {
constexpr unsigned capabilities(int build) noexcept {
    switch(build) {
#define FL_BUILD(id) case id: return FL_CAPS(id);
#include "variants.def"
#undef FL_BUILD
    default:return 0;
    }
}
constexpr bool has(int build,unsigned requested) noexcept {
    return requested && (capabilities(build)&requested)==requested;
}
}
#endif
