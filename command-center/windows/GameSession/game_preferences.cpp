#define NOMINMAX
#include "../localized_error.hpp"
#include <windows.h>
#include "game_preferences.hpp"
#include "game_preferences_store.hpp"
#include <stdexcept>
#include <utility>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
std::string pathString(const fs::path &path) {
    auto utf8 = path.u8string();
    return std::string(utf8.begin(), utf8.end());
}
} // namespace

json readGamePreferences(const fs::path &file) {
    return cli::read_game_preferences(file);
}

std::optional<GamePreference> readGamePreference(const fs::path &file, const std::string &gameId) {
    const auto entries = readGamePreferences(file);
    if (!entries.contains(gameId))
        return std::nullopt;
    const auto &value = entries.at(gameId);
    std::optional<fs::path> save;
    if (value.contains("save") && value.at("save").is_string())
        save = fs::u8path(value.at("save").get<std::string>());
    return GamePreference{fs::u8path(value.at("rom").get<std::string>()), save,
                          value.at("scale").get<int>()};
}

void saveGameRomPreference(const fs::path &file, const std::string &gameId, const fs::path &rom) {
    const auto entries = readGamePreferences(file);
    std::optional<fs::path> save;
    int scale = 2;
    if (entries.contains(gameId)) {
        const auto &value = entries[gameId];
        scale = value.at("scale").get<int>();
        if (value.contains("save") && value["save"].is_string())
            save = fs::u8path(value["save"].get<std::string>());
    }
    saveGamePreference(file, gameId, {rom, save, scale});
}

void saveGameSavePreference(const fs::path &file, const std::string &gameId, GamePreference current,
                            std::optional<fs::path> save) {
    current.save = std::move(save);
    saveGamePreference(file, gameId, current);
}

bool saveGameScalePreference(const fs::path &file, const std::string &gameId, int scale) {
    auto current = readGamePreference(file, gameId);
    if (!current || current->scale == scale)
        return false;
    current->scale = scale;
    saveGamePreference(file, gameId, *current);
    return true;
}

void saveGamePreference(const fs::path &file, const std::string &gameId,
                        const GamePreference &value) {
    const auto values = cli::merged_game_preferences(
        file, gameId,
        {{"rom", pathString(value.rom)},
         {"save", value.save ? json(pathString(*value.save)) : json(nullptr)},
         {"scale", value.scale}});
    fs::create_directories(file.parent_path());
    fs::path temporary;
    HANDLE handle = INVALID_HANDLE_VALUE;
    for (unsigned i = 0; i < 100 && handle == INVALID_HANDLE_VALUE; ++i) {
        temporary = file.parent_path() /
                    (L".retro-preferences-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                     std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i) + L".tmp");
        handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS)
            throw LocalizedError("windows.errors.cannot_create_temporary_settings_file");
    }
    if (handle == INVALID_HANDLE_VALUE)
        throw LocalizedError("windows.errors.cannot_create_temporary_settings_file");
    try {
        auto bytes = values.dump(2) + "\n";
        DWORD written = 0;
        if (bytes.size() > MAXDWORD ||
            !WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
            written != bytes.size() || !FlushFileBuffers(handle))
            throw LocalizedError("windows.errors.cannot_write_game_test_settings");
        CloseHandle(handle);
        handle = INVALID_HANDLE_VALUE;
        if (!MoveFileExW(temporary.c_str(), file.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw LocalizedError("windows.errors.cannot_save_game_test_settings");
    } catch (...) {
        if (handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
        DeleteFileW(temporary.c_str());
        throw;
    }
}
