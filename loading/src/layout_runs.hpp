#pragma once
#include <string>
#include <string_view>

// One stateless adapter for stock, generated, dense Tiled data.
// The caller must supply the digest from the pinned, read-only archive.
namespace fl8::layout {
struct Size { unsigned cells=0, zeros=0, runs=0; };
bool prepare(std::string_view archive, std::string_view name, std::string_view source,
             std::string& out, Size& size) noexcept;
}
