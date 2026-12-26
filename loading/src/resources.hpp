#pragma once
#include <windows.h>
#include <array>
#include <cstdint>
// Count payload owned by these caches, never the game's working set.
// An age is the current continuous nonempty interval, including handoffs.
// Lock order is strictly owner -> one ledger. No owner callback under a ledger.
namespace fl8 {
enum Pool : unsigned { Archive, CatalogText, CatalogMedia, Animation, Texture, Shader, LocalRam, PoolCount };
struct Payload { uint64_t live=0,peak=0,since=0,released=0; };
struct Ledger {
    SRWLOCK lock=SRWLOCK_INIT;
    Payload payload{};
    void replace(uint64_t old,uint64_t current) noexcept {
        if(current==old)return;
        AcquireSRWLockExclusive(&lock);
        auto& p=payload;
        if(!p.live)p.since=GetTickCount64();
        p.live=p.live-old+current;
        if(!p.live)p.since=0;
        if(p.live>p.peak)p.peak=p.live;
        p.released+=old;
        ReleaseSRWLockExclusive(&lock);
    }
    Payload read() noexcept {
        AcquireSRWLockShared(&lock);
        auto p=payload;
        ReleaseSRWLockShared(&lock);
        return p;
    }
};
// Trivial lifetime, one ledger per DLL even across late worker exits.
inline constinit std::array<Ledger,PoolCount> resources{};
inline void add(Pool p,uint64_t n) noexcept {resources[p].replace(0,n);}
inline void drop(Pool p,uint64_t n) noexcept {resources[p].replace(n,0);}
}
