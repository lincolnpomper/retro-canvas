#pragma once
#include <windows.h>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

struct GameSessionOptions {
    std::filesystem::path workspace, cli, rom, retroarch, cores, sessions;
    std::wstring gameId;
    int scale;
    std::optional<std::filesystem::path> save;
};

struct GameSessionProcess {
    HANDLE process = nullptr;
    HANDLE reader = nullptr;
    HANDLE monitor = nullptr;
};

GameSessionProcess startGameSession(const GameSessionOptions &options,
                                    std::wstring (*quoteArg)(const std::wstring &));
void monitorGameSession(HANDLE reader, HANDLE monitor,
                        const std::function<void(const std::filesystem::path &)> &onStarted,
                        const std::function<void(DWORD, bool, const std::string &)> &onFinished);
