#pragma once
#include "dstfast.hpp"
#include <filesystem>
#include <string>
#include <string_view>
namespace dst768513 {
struct Member {
    uint32_t crc, packed, bytes, offset;
    bool operator==(const Member&)const = default;
};
void start_resources(const std::filesystem::path&,Log);
void stream_report(const char*) noexcept;
bool known_animation(std::string_view);
bool decode_member(const Member&,const unsigned char*,unsigned char*) noexcept;
void prime_stream(const std::filesystem::path&,unsigned) noexcept;
void cancel_prime() noexcept;
void expire_prime() noexcept;
bool native_layout() noexcept;
bool hint_bundles(const std::filesystem::path&,unsigned,bool) noexcept;
void prepare_stream(const std::filesystem::path&,Log);
void stream_stats(Log,const char*) noexcept;
bool prepare_shaders(Log);
void shader_stats(Log);
}
