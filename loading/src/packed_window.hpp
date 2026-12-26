#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <mutex>
#include <new>

namespace dst768513 {
// A single, bounded input buffer per client. This contains only transient
// compressed bytes from the game's open stream. It is never a decoded hit.
// Move ownership out while a read is in flight (including nested callbacks).
// No mutex is held over I/O, decoding or an allocation.
class PackedWindow {
    using Byte=unsigned char;
    static constexpr size_t initial=64u<<10, upper=4u<<20;
    mutable std::mutex mu;
    std::unique_ptr<Byte[]> idle;
    size_t capacity=0;
    bool enabled=true;
    uint64_t epoch=0,hits=0,reused=0,allocations=0,peak=0;
public:
    struct Stats { uint64_t hits,reused,allocations,peak,retained; };
    Stats stats() const {
        std::lock_guard hold(mu);
        return {hits,reused,allocations,peak,capacity};
    }
    void loading(bool value){
        std::unique_ptr<Byte[]> drop;
        {
            std::lock_guard hold(mu);
            enabled=value;
            ++epoch;
            if(!enabled){drop=std::move(idle);capacity=0;}
        }
    }
    class Input {
        PackedWindow& pool;
        std::unique_ptr<Byte[]> data;
        uint64_t epoch=0;
        size_t bytes=0;
        bool save=false;
    public:
        Input(PackedWindow& p,size_t n):pool(p){
            if(!n)return;
            {
                std::lock_guard hold(pool.mu);
                epoch=pool.epoch;
                save=pool.enabled&&n<=upper;
                if(save&&pool.capacity>=n){
                    bytes=pool.capacity;pool.capacity=0;
                    data=std::move(pool.idle);
                    ++pool.hits;pool.reused+=n;
                    return;
                }
                ++pool.allocations;
            }
            bytes=save?initial:n;
            while(bytes<n)bytes*=2;
            data.reset(new(std::nothrow) Byte[bytes]);
            if(!data&&bytes!=n){
                bytes=n;data.reset(new(std::nothrow) Byte[n]);
            }
        }
        Input(const Input&)=delete;
        Input& operator=(const Input&)=delete;
        ~Input(){
            if(!save||!data)return;
            std::lock_guard hold(pool.mu);
            if(pool.enabled&&pool.epoch==epoch&&bytes>pool.capacity){
                data.swap(pool.idle);
                pool.capacity=bytes;
                pool.peak=std::max<uint64_t>(pool.peak,bytes);
            }
        }
        Byte* get()const noexcept{return data.get();}
    };
};
}
