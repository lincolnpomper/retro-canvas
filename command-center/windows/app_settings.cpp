#define NOMINMAX
#include <windows.h>
#include "app_settings.hpp"
#include <fstream>
#include <regex>
#include <stdexcept>

namespace fs = std::filesystem;
using nlohmann::json;
namespace {
const char* const keys[] = {"workspace", "layout_projects", "test_sessions", "screenshots", "console_host", "retroarch", "retroarch_cores"};
std::string utf8(const fs::path& path) { auto s = path.u8string(); return std::string(s.begin(), s.end()); }
void validate(const json& values) {
    if (!values.is_object()) throw std::runtime_error("Settings must be a JSON object.");
    for (const char* key : keys) {
        if (!values.contains(key) || !values.at(key).is_string()) throw std::runtime_error(std::string("Invalid setting: ") + key);
        const auto value = values.at(key).get<std::string>();
        if (value.empty() || value.find_first_of("\r\n") != std::string::npos || value.find('\0') != std::string::npos) throw std::runtime_error(std::string("Invalid setting: ") + key);
        if (std::string(key) == "console_host") {
            if (value.front() == '-' || !std::regex_match(value, std::regex("[A-Za-z0-9_@.:-]+"))) throw std::runtime_error("Invalid console host.");
        } else if (!fs::u8path(value).is_absolute()) throw std::runtime_error(std::string("Setting must be an absolute path: ") + key);
    }
}
}
json readAppSettings(const fs::path& file, const fs::path& home) {
    auto base = home / L"Documents" / L"Retro-Canvas";
    json result = {{"workspace",utf8(base)}, {"layout_projects",utf8(base/L"layout-projects")}, {"test_sessions",utf8(base/L"testing")},
                   {"screenshots",utf8(base/L"screenshots")}, {"console_host","rgdsplus.local"},
                   {"retroarch",utf8(home/L"AppData/Roaming/RetroArch/retroarch.exe")}, {"retroarch_cores",utf8(home/L"AppData/Roaming/RetroArch/cores")}};
    if (fs::exists(file)) {
        std::ifstream in(file, std::ios::binary); if (!in) throw std::runtime_error("Cannot read settings.");
        auto saved = json::parse(in); if (!saved.is_object()) throw std::runtime_error("Settings must be a JSON object.");
        for (const char* key : keys) if (saved.contains(key)) result[key] = saved.at(key);
    }
    validate(result); return result;
}
void writeAppSettings(const fs::path& file, const json& settings) {
    validate(settings);
    json output = settings;
    // Refuse to overwrite a malformed existing file, including when all new values are valid.
    if (fs::exists(file)) {
        std::ifstream in(file, std::ios::binary); if (!in) throw std::runtime_error("Cannot read existing settings.");
        auto existing = json::parse(in); if (!existing.is_object()) throw std::runtime_error("Invalid existing settings.");
        auto merged = settings; for (const char* key : keys) if (existing.contains(key)) merged[key] = existing.at(key); validate(merged);
        for (auto it = existing.begin(); it != existing.end(); ++it)
            if (!output.contains(it.key())) output[it.key()] = it.value();
    }
    fs::create_directories(file.parent_path()); fs::path temporary; HANDLE handle = INVALID_HANDLE_VALUE;
    for (unsigned i=0; i<100 && handle == INVALID_HANDLE_VALUE; ++i) {
        temporary = file.parent_path() / (L".retro-settings-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i) + L".tmp");
        handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) throw std::runtime_error("Cannot create temporary settings file.");
    }
    if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot create temporary settings file.");
    try {
        auto data = output.dump(2) + "\n"; DWORD written = 0;
        if (data.size() > MAXDWORD || !WriteFile(handle, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) || written != data.size() || !FlushFileBuffers(handle)) throw std::runtime_error("Cannot write settings.");
        CloseHandle(handle); handle = INVALID_HANDLE_VALUE;
        if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) throw std::runtime_error("Cannot save settings.");
    } catch (...) { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); DeleteFileW(temporary.c_str()); throw; }
}
