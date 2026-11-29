#pragma once
#include "companion.hpp"
#include <filesystem>
namespace cli {
companion::Json read_settings(const std::filesystem::path &settings_file, const std::filesystem::path &user_home, bool windows);
}
