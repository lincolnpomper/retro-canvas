#pragma once
#include <filesystem>
#include <nlohmann/json.hpp>

// Values use the same keys as the CLI and are encoded as UTF-8 paths.
nlohmann::json readAppSettings(const std::filesystem::path &file,
                               const std::filesystem::path &home);
void writeAppSettings(const std::filesystem::path &file, const nlohmann::json &settings);
// Creates the first settings file without replacing one created concurrently.
void createAppSettings(const std::filesystem::path &file, const nlohmann::json &settings);
