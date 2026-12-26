#pragma once
#include <filesystem>
#include "../../profiles/capabilities.h"
namespace flprofile {
int identify(const std::filesystem::path& path, bool client) noexcept;
}
// Returns 0 for unreviewed binaries, including a known binary in the wrong role.
int fl_current_build() noexcept;
const char* fl_build_label() noexcept;
