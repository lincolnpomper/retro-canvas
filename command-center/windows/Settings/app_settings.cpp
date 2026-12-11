#define NOMINMAX
#include "../localized_error.hpp"
#include <windows.h>
#include "app_settings.hpp"
#include "settings.hpp"
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
std::string utf8(const fs::path &path) {
    auto s = path.u8string();
    return std::string(s.begin(), s.end());
}

fs::path discoverRetroArch(const fs::path &home) {
    std::vector<fs::path> candidates = {home / L"AppData/Roaming/RetroArch",
                                        home / L"AppData/Local/Programs/RetroArch"};
    if (const auto *drive = _wgetenv(L"SystemDrive"); drive && *drive) {
        auto root = fs::path(std::wstring(drive) + L"\\");
        candidates.push_back(root / L"Games/RetroArch");
        candidates.push_back(root / L"RetroArch");
    }
    for (const auto *variable : {L"ProgramFiles(x86)", L"ProgramFiles"}) {
        const auto *value = _wgetenv(variable);
        if (value && *value)
            candidates.push_back(fs::path(value) / L"Steam/steamapps/common/RetroArch");
    }
    for (const auto &candidate : candidates) {
        std::error_code ec;
        if (fs::is_regular_file(candidate / L"retroarch.exe", ec) &&
            fs::is_directory(candidate / L"cores", ec)) {
            auto result = candidate;
            return result.make_preferred();
        }
    }
    return {};
}
} // namespace

json readAppSettings(const fs::path &file, const fs::path &home) {
    const auto saved = cli::read_settings_file(file);
    auto defaults = cli::settings_defaults(home, true);
    // Only suggest a matched pair when neither value was explicitly configured.
    if (!saved.contains("retroarch") && !saved.contains("retroarch_cores")) {
        auto installation = discoverRetroArch(home);
        if (!installation.empty()) {
            defaults["retroarch"] = utf8(installation / L"retroarch.exe");
            defaults["retroarch_cores"] = utf8(installation / L"cores");
        }
    }
    return cli::effective_settings(defaults, saved);
}

namespace {
void saveSettings(const fs::path &file, const json &settings, bool replace) {
    const auto output = replace ? cli::merged_settings(file, settings)
                                : cli::effective_settings(settings, json::object());
    fs::create_directories(file.parent_path());
    fs::path temporary;
    HANDLE handle = INVALID_HANDLE_VALUE;
    for (unsigned i = 0; i < 100 && handle == INVALID_HANDLE_VALUE; ++i) {
        temporary = file.parent_path() /
                    (L".retro-settings-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                     std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i) + L".tmp");
        handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS)
            throw LocalizedError("windows.errors.cannot_create_temporary_settings_file");
    }
    if (handle == INVALID_HANDLE_VALUE)
        throw LocalizedError("windows.errors.cannot_create_temporary_settings_file");
    try {
        auto data = output.dump(2) + "\n";
        DWORD written = 0;
        if (data.size() > MAXDWORD ||
            !WriteFile(handle, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) ||
            written != data.size() || !FlushFileBuffers(handle))
            throw LocalizedError("windows.errors.cannot_write_settings");
        CloseHandle(handle);
        handle = INVALID_HANDLE_VALUE;
        if (!MoveFileExW(temporary.c_str(), file.c_str(),
                         MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)))
            throw LocalizedError("windows.errors.cannot_save_settings_the_file_may_already_exist");
    } catch (...) {
        if (handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
        DeleteFileW(temporary.c_str());
        throw;
    }
}
} // namespace

void writeAppSettings(const fs::path &file, const json &settings) {
    saveSettings(file, settings, true);
}

void createAppSettings(const fs::path &file, const json &settings) {
    saveSettings(file, settings, false);
}
