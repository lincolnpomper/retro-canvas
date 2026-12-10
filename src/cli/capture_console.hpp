#pragma once
#include "companion.hpp"
#include <filesystem>

namespace cli {
void capture_console(const companion::Json &settings, const std::filesystem::path &ssh = "ssh",
                     bool json = false);
}
