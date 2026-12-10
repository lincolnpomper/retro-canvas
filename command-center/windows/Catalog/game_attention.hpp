#pragma once
#include "game_catalog.hpp"
#include "../localization.hpp"
#include "../runtime_diagnostics.hpp"
#include <functional>

struct GameAttention {
    std::wstring message;
    bool showSettings = false;
    bool showWorkspaceUpdate = false;
    bool ready = false;
};

GameAttention
buildGameAttention(const Game &game, bool canTest, const std::wstring &catalogIssue,
                   const LocalizedText &text,
                   const std::function<bool(const std::string &)> &hasText,
                   const std::function<std::wstring(const std::string &)> &wide,
                   const std::function<std::vector<RuntimeIssue>()> &checkRuntime,
                   const std::function<std::wstring(const RuntimeIssue &)> &runtimeMessage,
                   const std::function<std::wstring(const std::exception &)> &displayError);
