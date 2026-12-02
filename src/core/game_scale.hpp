#pragma once
#include <optional>
#include <filesystem>

namespace companion {
int integer_game_scale(double width, double height, int native_width, int native_height);
std::optional<int> game_log_scale(const std::filesystem::path &, int native_width,
                                  int native_height);
} // namespace companion
