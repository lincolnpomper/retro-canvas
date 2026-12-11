#pragma once
#include "companion.hpp"
#include <filesystem>
#include <string>

namespace cli {
companion::Json identify_rom(const std::filesystem::path &workspace,
                             const std::filesystem::path &rom, const std::string &expected = {});
}
