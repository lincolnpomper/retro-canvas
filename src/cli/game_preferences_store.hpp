#pragma once

#include <filesystem>
#include <string>
#include <nlohmann/json.hpp>

namespace cli {
nlohmann::json read_game_preferences(const std::filesystem::path &file);
nlohmann::json merged_game_preferences(const std::filesystem::path &file, const std::string &game,
                                       const nlohmann::json &preference);
} // namespace cli
