#pragma once
#include "companion.hpp"
#include <filesystem>
#include <string>

namespace cli {
// Internal preparation engine. The native launcher and transport are not wired yet.
companion::Json prepare_console(const std::filesystem::path &workspace, const std::string &game,
                                const std::filesystem::path &renderer,
                                const std::filesystem::path &launcher,
                                const std::filesystem::path &output, const std::string &version,
                                const std::string &rom, const std::string &core,
                                const std::string &save = {},
                                const std::string &device = "rg-ds-plus");
} // namespace cli
