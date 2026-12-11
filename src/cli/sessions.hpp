#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace cli {
struct SavedSession {
    std::filesystem::path path;
    bool has_save;
};

std::vector<std::filesystem::path> sessions(const std::filesystem::path &folder);
std::vector<SavedSession> sessions_for_game(const std::filesystem::path &folder,
                                            const std::string &game);
bool game_process_running(bool include_canvas = true);
void clean_sessions(const std::filesystem::path &folder,
                    const std::vector<std::filesystem::path> &targets,
                    const std::function<bool()> &busy);
} // namespace cli
