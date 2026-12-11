#pragma once
#include "companion.hpp"
#include <filesystem>

namespace cli {
void capture_mac(const std::filesystem::path &workspace, const companion::Json &settings,
                 const std::filesystem::path &tools, std::filesystem::path session = {},
                 bool json = false);
}
