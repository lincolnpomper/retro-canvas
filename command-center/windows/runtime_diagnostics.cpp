#include "runtime_diagnostics.hpp"
#include "windows_session_profile.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
namespace fs = std::filesystem;
namespace {
bool file(const fs::path& path) { std::error_code ec; return fs::is_regular_file(path, ec); }
bool directory(const fs::path& path) { std::error_code ec; return fs::is_directory(path, ec); }
}
std::vector<RuntimeIssue> checkGameRuntime(const RuntimePaths& p) {
    std::vector<RuntimeIssue> issues;
    if (!file(p.cli)) issues.push_back({L"Command Center tools are missing. Rebuild the native CLI and panel, then reopen the app."});
    if (!file(p.panel)) issues.push_back({L"The Retro Canvas panel is missing. Rebuild the native CLI and panel, then reopen the app."});
    if (!file(p.retroarch)) issues.push_back({L"RetroArch was not found. Install it or choose retroarch.exe in Settings.", true});
    if (!directory(p.cores)) issues.push_back({L"The RetroArch cores folder is unavailable. Choose the cores folder in Settings.", true});
    else {
        try {
            std::ifstream input(p.profile, std::ios::binary);
            auto profile = nlohmann::json::parse(input);
            auto name = cli::windows_session_core(profile);
            auto core = fs::u8path(name);
            if (!file(p.cores / core)) issues.push_back({L"The required core " + core.wstring() + L" is missing. Install it in RetroArch or select the correct cores folder in Settings.", true});
        } catch (...) {
            issues.push_back({L"The game profile does not identify a valid Windows core. Restore the game files and refresh the game list."});
        }
    }
    std::error_code ec;
    const bool exists = fs::exists(p.sessions, ec);
    if (ec || (exists && !directory(p.sessions)))
        issues.push_back({L"The test sessions location is unavailable or is not a folder. Choose another location in Settings.", true});
    return issues;
}
