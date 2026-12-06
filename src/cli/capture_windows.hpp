#pragma once
#include "companion.hpp"
#include <filesystem>

namespace cli {
void capture_windows(const companion::Json &settings, const std::filesystem::path &session,
                     bool json);
}
