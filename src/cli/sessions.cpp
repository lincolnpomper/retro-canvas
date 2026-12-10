#include "sessions.hpp"
#include <algorithm>
#include <array>
#include <cwctype>
#include <regex>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#elif defined(__APPLE__)
#include <sys/types.h>
#include <sys/sysctl.h>
#include <cstring>
#elif defined(__linux__)
#include <fstream>
#endif
namespace fs = std::filesystem;

namespace cli {
static bool plain_entry(const fs::path &path, bool directory) {
#ifdef _WIN32
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        return false;
#endif
    std::error_code ec;
    const auto state = fs::symlink_status(path, ec);
    return !ec && (directory ? fs::is_directory(state) : fs::is_regular_file(state));
}

std::vector<fs::path> sessions(const fs::path &folder) {
    std::vector<fs::path> result;
    if (!fs::exists(folder))
        return result;
    if (!fs::is_directory(folder))
        throw std::runtime_error("Test sessions path is not a directory: " + folder.string());
    static const std::basic_regex<fs::path::value_type> pattern(
        fs::path("session-[0-9]{8}-[0-9]{6}-[0-9]{6}-[a-z0-9_]{8}").native());
    for (const auto &entry : fs::directory_iterator(folder))
        if (std::regex_match(entry.path().filename().native(), pattern) &&
            plain_entry(entry.path(), true))
            result.push_back(entry.path());
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<SavedSession> sessions_for_game(const fs::path &folder, const std::string &game) {
    static const std::regex pattern("[a-z0-9]+(-[a-z0-9]+)*");
    if (!std::regex_match(game, pattern))
        throw std::runtime_error("Invalid game ID.");
    std::vector<SavedSession> result;
    for (const auto &path : sessions(folder)) {
        const auto marker = path / "profile-id.txt";
        if (!plain_entry(marker, false))
            continue;
        std::ifstream input(marker, std::ios::binary);
        std::array<char, 4097> buffer;
        input.read(buffer.data(), buffer.size());
        if (!input.eof() || input.bad() || input.gcount() == 0)
            continue;
        std::string id(buffer.data(), static_cast<size_t>(input.gcount()));
        const auto last = id.find_last_not_of(" \t\r\n");
        if (last == std::string::npos)
            continue;
        id.resize(last + 1);
        if (id == game)
            result.push_back({path, plain_entry(path / (game + ".srm"), false)});
    }
    return result;
}

bool game_process_running(bool include_canvas) {
#ifdef _WIN32
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot check running applications.");
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool running = false;
    if (!Process32FirstW(snapshot, &entry)) {
        CloseHandle(snapshot);
        throw std::runtime_error("Cannot enumerate running applications.");
    }
    do {
        std::wstring name(entry.szExeFile);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
        if (name == L"retroarch.exe" || (include_canvas && name == L"retro-canvas.exe")) {
            running = true;
            break;
        }
    } while (Process32NextW(snapshot, &entry));
    CloseHandle(snapshot);
    return running;
#elif defined(__APPLE__)
    int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
    size_t bytes = 0;
    if (sysctl(mib, 4, nullptr, &bytes, nullptr, 0) != 0)
        throw std::runtime_error("Cannot check running applications.");
    std::vector<kinfo_proc> processes(bytes / sizeof(kinfo_proc) + 64);
    bytes = processes.size() * sizeof(kinfo_proc);
    if (sysctl(mib, 4, processes.data(), &bytes, nullptr, 0) != 0)
        throw std::runtime_error("Cannot enumerate running applications.");
    for (size_t i = 0; i < bytes / sizeof(kinfo_proc); ++i) {
        const auto *name = processes[i].kp_proc.p_comm;
        if (!std::strcmp(name, "RetroArch") || !std::strcmp(name, "retroarch") ||
            (include_canvas && !std::strcmp(name, "retro-canvas")))
            return true;
    }
    return false;
#elif defined(__linux__)
    for (const auto &entry : fs::directory_iterator("/proc")) {
        auto pid = entry.path().filename().string();
        if (pid.empty() || !std::all_of(pid.begin(), pid.end(),
                                        [](unsigned char c) { return c >= '0' && c <= '9'; }))
            continue;
        std::ifstream file(entry.path() / "comm");
        std::string name;
        std::getline(file, name);
        if (name == "RetroArch" || name == "retroarch" ||
            (include_canvas && name == "retro-canvas"))
            return true;
    }
    return false;
#else
    throw std::runtime_error("Cannot check running games on this platform; deletion is disabled.");
#endif
}

void clean_sessions(const fs::path &folder, const std::vector<fs::path> &targets,
                    const std::function<bool()> &busy) {
    if (busy())
        throw std::runtime_error(
            "Close the running game and Retro Canvas before deleting sessions.");
    const auto current = sessions(folder);
    for (const auto &path : targets) {
        if (std::find(current.begin(), current.end(), path) == current.end())
            throw std::runtime_error("Session changed before deletion: " + path.string());
        if (!plain_entry(path, true))
            throw std::runtime_error("Session changed before deletion: " + path.string());
        fs::remove_all(path);
    }
}
} // namespace cli
