#pragma once
#include "companion.hpp"
#include <filesystem>

namespace cli {
companion::Json import_memory_maps(const std::filesystem::path &workspace,
                                   const std::filesystem::path &source);
void write_memory_maps(const companion::Json &profiles, const std::filesystem::path &output);
} // namespace cli
