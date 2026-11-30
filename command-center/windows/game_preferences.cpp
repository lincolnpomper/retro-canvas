#define NOMINMAX
#include <windows.h>
#include "game_preferences.hpp"
#include <fstream>
#include <regex>
#include <stdexcept>

namespace fs = std::filesystem;
using nlohmann::json;
namespace {
bool validId(const std::string& id) { return std::regex_match(id, std::regex("[a-z0-9]+(-[a-z0-9]+)*")); }
bool validPath(const std::string& text) {
    if (text.empty() || text.find_first_of("\r\n") != std::string::npos || text.find('\0') != std::string::npos) return false;
    try { return fs::u8path(text).is_absolute(); } catch (...) { return false; }
}
std::string pathString(const fs::path& path) {
    auto utf8 = path.u8string(); return std::string(utf8.begin(), utf8.end());
}
void validate(const json& values) {
    if (!values.is_object()) throw std::runtime_error("Invalid game test settings.");
    for (auto it = values.begin(); it != values.end(); ++it) {
        const auto& entry = it.value();
        if (!validId(it.key()) || !entry.is_object() || !entry.contains("rom") || !entry["rom"].is_string() || !validPath(entry["rom"].get<std::string>()) ||
            (entry.contains("save") && !(entry["save"].is_null() || (entry["save"].is_string() && validPath(entry["save"].get<std::string>())))) ||
            !entry.contains("scale") || !entry["scale"].is_number_integer() || entry["scale"].get<long long>() < 1 || entry["scale"].get<long long>() > 6)
            throw std::runtime_error("Invalid game test settings.");
    }
}
}
json readGamePreferences(const fs::path& file) {
    if (!fs::exists(file)) return json::object();
    std::ifstream in(file, std::ios::binary); if (!in) throw std::runtime_error("Cannot read game test settings.");
    auto data = json::parse(in); validate(data); return data;
}
void saveGamePreference(const fs::path& file, const std::string& gameId, const GamePreference& value) {
    if (!validId(gameId)) throw std::runtime_error("Invalid game ID.");
    auto values = readGamePreferences(file);
    values[gameId] = {{"rom", pathString(value.rom)}, {"save", value.save ? json(pathString(*value.save)) : json(nullptr)}, {"scale", value.scale}};
    validate(values);
    fs::create_directories(file.parent_path());
    fs::path temporary;
    HANDLE handle = INVALID_HANDLE_VALUE;
    for (unsigned i=0; i<100 && handle == INVALID_HANDLE_VALUE; ++i) {
        temporary = file.parent_path() / (L".retro-preferences-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i) + L".tmp");
        handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) throw std::runtime_error("Cannot create temporary settings file.");
    }
    if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot create temporary settings file.");
    try {
        auto bytes = values.dump(2) + "\n"; DWORD written = 0;
        if (bytes.size() > MAXDWORD || !WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) || written != bytes.size() || !FlushFileBuffers(handle)) throw std::runtime_error("Cannot write game test settings.");
        CloseHandle(handle); handle = INVALID_HANDLE_VALUE;
        if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) throw std::runtime_error("Cannot save game test settings.");
    } catch (...) { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); DeleteFileW(temporary.c_str()); throw; }
}
