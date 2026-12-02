#pragma once
#include <filesystem>
#include <string>
namespace cli {
struct WindowsSessionOptions {
    std::filesystem::path rom, save, retroarch, cores, sessions;
    std::string expected;
    int seconds = 0, scale = 2, port = 55357;
    bool experimental = false, json_events = false;
};
int run_windows_session(const std::filesystem::path& workspace, const std::filesystem::path& tools, const WindowsSessionOptions& options);
}
