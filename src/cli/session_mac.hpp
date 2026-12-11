#pragma once
#include "companion.hpp"
#include <filesystem>
#include <functional>
#include <string>

namespace cli {
struct MacSessionOptions {
    std::filesystem::path rom, save, replay, layout, export_save;
    std::string expected_profile;
    int seconds = 0, frames = 0, port = 55357, game_scale = 1;
    bool discard = false, json_events = false;
};

int run_mac_session(const std::filesystem::path &workspace, const companion::Json &settings,
                    const std::filesystem::path &tools, const MacSessionOptions &options,
                    const std::function<bool()> &busy);
} // namespace cli
