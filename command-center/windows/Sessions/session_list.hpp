#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
enum class SessionActivity { inactive, active, unknown };

struct SavedSessionInfo {
    std::filesystem::path path;
    bool hasSave;
    SessionActivity activity;
    uint32_t volume;
    uint64_t fileIndex;
};

std::vector<SavedSessionInfo> listSavedSessions(const std::filesystem::path &root,
                                                const std::wstring &game,
                                                bool gameStarting = false);
