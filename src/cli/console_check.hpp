#pragma once
#include "companion.hpp"
#include <filesystem>
#include <string>

namespace cli {
void verify_console_binary(const std::filesystem::path &binary);
companion::Json console_check(const std::filesystem::path &workspace, const std::string &game,
                              const std::filesystem::path &binary);
} // namespace cli
