#include "sessions.hpp"
#include <algorithm>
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
std::vector<fs::path> sessions(const fs::path &folder) {
    std::vector<fs::path> result;
    if (!fs::exists(folder)) return result;
    if (!fs::is_directory(folder)) throw std::runtime_error("Test sessions path is not a directory: " + folder.string());
    const std::regex pattern("session-[0-9]{8}-[0-9]{6}-[0-9]{6}-[a-z0-9_]{8}");
    for (const auto &entry : fs::directory_iterator(folder))
        if (!entry.is_symlink() && entry.is_directory() && std::regex_match(entry.path().filename().string(), pattern)) result.push_back(entry.path());
    std::sort(result.begin(), result.end());
    return result;
}
std::vector<fs::path> sessions_for_game(const fs::path &folder,const std::string &game) {
    if(!std::regex_match(game,std::regex("[a-z0-9]+(-[a-z0-9]+)*"))) throw std::runtime_error("Invalid game ID.");
    std::vector<fs::path> result;
    for(const auto &path:sessions(folder)) {
        const auto file=path/"profile-id.txt";std::error_code ec;
        const auto status=fs::symlink_status(file,ec);
        if(ec || fs::is_symlink(status) || !fs::is_regular_file(status) || fs::file_size(file,ec)>4096 || ec)continue;
        std::ifstream input(file);std::string id;std::getline(input,id);
        auto first=id.find_first_not_of(" \t\r\n"),last=id.find_last_not_of(" \t\r\n");
        id=first==std::string::npos?std::string():id.substr(first,last-first+1);
        std::string extra;while(std::getline(input,extra))if(extra.find_first_not_of(" \t\r")!=std::string::npos){id.clear();break;}
        if(id==game)result.push_back(path);
    }
    return result;
}
bool game_process_running(bool include_canvas) {
#ifdef _WIN32
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot check running applications.");
    PROCESSENTRY32W entry{}; entry.dwSize = sizeof(entry); bool running = false;
    if (!Process32FirstW(snapshot, &entry)) { CloseHandle(snapshot); throw std::runtime_error("Cannot enumerate running applications."); }
    do {
        std::wstring name(entry.szExeFile);
        std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
        if (name == L"retroarch.exe" || (include_canvas && name == L"retro-canvas.exe")) { running = true; break; }
    } while (Process32NextW(snapshot, &entry));
    CloseHandle(snapshot); return running;
#elif defined(__APPLE__)
    int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0}; size_t bytes = 0;
    if (sysctl(mib, 4, nullptr, &bytes, nullptr, 0) != 0) throw std::runtime_error("Cannot check running applications.");
    std::vector<kinfo_proc> processes(bytes / sizeof(kinfo_proc) + 64);
    bytes = processes.size() * sizeof(kinfo_proc);
    if (sysctl(mib, 4, processes.data(), &bytes, nullptr, 0) != 0) throw std::runtime_error("Cannot enumerate running applications.");
    for (size_t i = 0; i < bytes / sizeof(kinfo_proc); ++i) {
        const auto *name = processes[i].kp_proc.p_comm;
        if (!std::strcmp(name, "RetroArch") || !std::strcmp(name, "retroarch") || (include_canvas && !std::strcmp(name, "retro-canvas"))) return true;
    }
    return false;
#elif defined(__linux__)
    for (const auto &entry : fs::directory_iterator("/proc")) {
        auto pid = entry.path().filename().string();
        if (pid.empty() || !std::all_of(pid.begin(), pid.end(), [](unsigned char c) { return c >= '0' && c <= '9'; })) continue;
        std::ifstream file(entry.path()/"comm"); std::string name; std::getline(file, name);
        if (name == "RetroArch" || name == "retroarch" || (include_canvas && name == "retro-canvas")) return true;
    }
    return false;
#else
    throw std::runtime_error("Cannot check running games on this platform; deletion is disabled.");
#endif
}
void clean_sessions(const fs::path &folder, const std::vector<fs::path> &targets, const std::function<bool()> &busy) {
    if (busy()) throw std::runtime_error("Close the running game and Retro Canvas before deleting sessions.");
    const auto current = sessions(folder);
    for (const auto &path : targets) {
        if (std::find(current.begin(), current.end(), path) == current.end()) throw std::runtime_error("Session changed before deletion: " + path.string());
        if (fs::is_symlink(path) || !fs::is_directory(path)) throw std::runtime_error("Session changed before deletion: " + path.string());
        fs::remove_all(path);
    }
}
}
