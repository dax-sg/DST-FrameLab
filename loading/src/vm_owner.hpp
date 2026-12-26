#pragma once
#include "../../core/runtime/context.h"

// All entry points here run on the VM lifecycle thread. Read the same
// binding the native entry will check. Never claim it in the preloader.
// Only one compiled profile can be active. Looking at the existing slots
// also avoids probing or hashing an EXE during the early prewarm callback.
extern "C" {
#define FL_BUILD(id) extern FlNativeContext fl_context_##id;
#include "../../profiles/variants.def"
#undef FL_BUILD
}
namespace fl8 {
inline bool accepts_loader_vm(const lua_State* L) noexcept {
    if(!L)return false;
#define FL_BUILD(id) if(const auto* owner=fl_context_##id.vm.owner; owner && owner!=L)return false;
#include "../../profiles/variants.def"
#undef FL_BUILD
    return true;
}
}
