#pragma once
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace dst768513 {
// Resolve the simulation dispatch table by two independent entries. Only
// called after client layout approval. Never infer a struct ABI from a match.
inline size_t simulation_table(const unsigned char* bytes,size_t size,
                               uintptr_t libraries,uintptr_t reset) noexcept {
    constexpr size_t stride=sizeof(uintptr_t);
    size_t found=SIZE_MAX;
    if(!bytes||!libraries||!reset||size<5*stride)return found;
    for(size_t off=0;off<=size-5*stride;off+=stride){
        uintptr_t a{},b{};
        std::memcpy(&a,bytes+off,stride);
        if(a!=libraries)continue;
        std::memcpy(&b,bytes+off+4*stride,stride);
        if(b!=reset)continue;
        if(found!=SIZE_MAX)return SIZE_MAX;
        found=off;
    }
    return found;
}
}
