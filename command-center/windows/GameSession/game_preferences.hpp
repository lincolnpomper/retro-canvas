#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <nlohmann/json.hpp>

struct GamePreference {
    std::filesystem::path rom;
    std::optional<std::filesystem::path> save;
    int scale;
};

// Reads the shared, unversioned per-game format. Invalid existing files are errors.
nlohmann::json readGamePreferences(const std::filesystem::path &file);
void saveGamePreference(const std::filesystem::path &file, const std::string &gameId,
                        const GamePreference &value);
std::optional<GamePreference> readGamePreference(const std::filesystem::path &file,
                                                 const std::string &gameId);
void saveGameRomPreference(const std::filesystem::path &file, const std::string &gameId,
                           const std::filesystem::path &rom);
void saveGameSavePreference(const std::filesystem::path &file, const std::string &gameId,
                            GamePreference current, std::optional<std::filesystem::path> save);
bool saveGameScalePreference(const std::filesystem::path &file, const std::string &gameId,
                             int scale);
