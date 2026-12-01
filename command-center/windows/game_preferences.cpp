#define NOMINMAX
#include <windows.h>
#include "game_preferences.hpp"
#include "game_preferences_store.hpp"
#include <stdexcept>

namespace fs = std::filesystem;
using nlohmann::json;
namespace {
std::string pathString(const fs::path& path) {
    auto utf8 = path.u8string(); return std::string(utf8.begin(), utf8.end());
}
}
json readGamePreferences(const fs::path& file) {
    return cli::read_game_preferences(file);
}
void saveGamePreference(const fs::path& file, const std::string& gameId, const GamePreference& value) {
    const auto values = cli::merged_game_preferences(file, gameId,
        {{"rom", pathString(value.rom)}, {"save", value.save ? json(pathString(*value.save)) : json(nullptr)}, {"scale", value.scale}});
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
