#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct Game {
    std::wstring id, title, initials, system;
    std::filesystem::path layout, sample;
    nlohmann::json warnings;
    std::vector<std::string> missingFiles;
    bool workshopReady, gameTesting;
    bool legacyProfile = false;
};

std::vector<Game> parseGameCatalog(const nlohmann::json &report,
                                   const std::filesystem::path &workspace);
std::vector<Game> readGameCatalog(const std::filesystem::path &cli,
                                  const std::filesystem::path &workspace, const std::wstring &game,
                                  std::wstring (*quoteArg)(const std::wstring &));
Game refreshSelectedGame(Game &listed, std::vector<Game> current, bool &markerChanged);
