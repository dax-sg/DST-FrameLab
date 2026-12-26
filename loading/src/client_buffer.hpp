#pragma once
#include <cstdint>
#include <cstring>
#include <immintrin.h>
namespace fl11::buffer {
using Byte=unsigned char;
// Only equality matters, never dictionary ordering. The input always
// comes from the game's current open stream and is checked byte for byte.
__attribute__((target("avx2"),noinline))
inline bool equal_large(const Byte* a,const Byte* b,size_t n) noexcept {
    while(n>=128){
        const auto eq0=_mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i*)a),_mm256_loadu_si256((const __m256i*)b));
        const auto eq1=_mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i*)(a+32)),_mm256_loadu_si256((const __m256i*)(b+32)));
        const auto eq2=_mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i*)(a+64)),_mm256_loadu_si256((const __m256i*)(b+64)));
        const auto eq3=_mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i*)(a+96)),_mm256_loadu_si256((const __m256i*)(b+96)));
        const auto all=_mm256_and_si256(_mm256_and_si256(eq0,eq1),_mm256_and_si256(eq2,eq3));
        if(_mm256_movemask_epi8(all)!=-1)return false;
        a+=128;b+=128;n-=128;
    }
    _mm256_zeroupper();
    return !n || !std::memcmp(a,b,n);
}
inline bool equal(const Byte* a,const Byte* b,size_t n) noexcept {
    if(n>=256 && __builtin_cpu_supports("avx2"))return equal_large(a,b,n);
    return !n || !std::memcmp(a,b,n);
}
}
