#pragma once
#include <filesystem>
#include <nlohmann/json.hpp>

namespace cli {
nlohmann::json settings_defaults(const std::filesystem::path &user_home, bool windows);
nlohmann::json read_settings_file(const std::filesystem::path &settings_file);
nlohmann::json effective_settings(const nlohmann::json &defaults, const nlohmann::json &stored);
nlohmann::json read_settings(const std::filesystem::path &settings_file,
                             const std::filesystem::path &user_home, bool windows);
nlohmann::json merged_settings(const std::filesystem::path &settings_file,
                               const nlohmann::json &settings);
} // namespace cli
