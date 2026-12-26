#pragma once
#include "dstfast.hpp"
#include <atomic>
#include <filesystem>
#include <iterator>
#include <memory>

namespace dst768513::early {
// The original seven read-only bundle directories. On both supported hosts
// the SAME prewarm job may build them only after handing off scripts.zip.
// While pending (or on failure) the existing reader calls Klei on misses.
// No callbacks into Lua, no second decoder and no reads of partial entries.
inline constexpr const char* bundles[]={"images.zip","shaders.zip","bigportraits.zip",
                                        "fonts.zip","anim_dynamic.zip","klump.zip","databundles.zip"};
struct Directories {
    Directories()=default;
    Directories(const Directories&)=delete;
    Directories& operator=(const Directories&)=delete;
    ~Directories();
    void build(const std::filesystem::path& scriptFile) noexcept;
    template<class Test> bool any(Test hit) const {
        if(!ready.load(std::memory_order_acquire))return false;
        for(auto* h:items)if(h&&hit(h))return true;
        return false;
    }
private:
    ZipCache* items[std::size(bundles)]{};
    std::atomic<bool> ready{false};
};
using DirectoriesRef=std::shared_ptr<Directories>;
}
