#pragma once
#include "session_list.hpp"
#include <functional>
#include <vector>
// Throws on invalid or active selections;
// on a later failure, the error includes the number already moved.
void recycleSessions(const std::filesystem::path &root, const std::wstring &game,
                     const std::vector<SavedSessionInfo> &selected,
                     const std::function<bool()> &gameRunning,
                     const std::function<void(const std::filesystem::path &)> &moveToBin,
                     const std::string &completedAction = "moved");
void moveSessionToRecycleBin(const std::filesystem::path &path);
// Only call after explicit confirmation and the same session identity checks as recycling.
void deleteSessionPermanently(const std::filesystem::path &path);
