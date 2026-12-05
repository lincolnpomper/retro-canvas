#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "workspace_startup.hpp"
#include "workspace_create.hpp"
#include "app_settings.hpp"
#include <stdexcept>

namespace fs = std::filesystem;
namespace {
std::string utf8(const fs::path& path) {
    auto value = path.u8string();
    return {value.begin(), value.end()};
}
}
fs::path windowsLocalAppDataFolder() {
    PWSTR value = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &value)))
        throw std::runtime_error("Windows could not locate the local application data folder.");
    fs::path result(value);
    CoTaskMemFree(value);
    return result;
}
fs::path initializeFirstWorkspace(const fs::path& source, const fs::path& localAppData,
                                 const fs::path& settingsFile, const fs::path& home) {
    const auto workspace = localAppData / L"Retro-Canvas";
    std::error_code ec;
    auto status = fs::symlink_status(workspace, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        throw std::runtime_error("The default workspace folder could not be checked.");
    if (!fs::exists(status)) createDesignerWorkspace(source, workspace);
    else if (fs::is_directory(status)) recoverDesignerWorkspace(workspace);
    if (!validDesignerWorkspace(workspace))
        throw std::runtime_error("The default Retro-Canvas folder already exists but is not a valid workspace. It was not changed; choose another folder in Settings.");
    auto settings = readAppSettings(settingsFile, home);
    settings["workspace"] = utf8(workspace);
    settings["layout_projects"] = utf8(workspace / L"layout-projects");
    settings["test_sessions"] = utf8(workspace / L"testing");
    settings["screenshots"] = utf8(workspace / L"screenshots");
    createAppSettings(settingsFile, settings);
    return workspace;
}
