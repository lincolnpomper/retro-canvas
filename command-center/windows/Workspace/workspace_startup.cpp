#define NOMINMAX
#include "../localized_error.hpp"
#include <windows.h>
#include <shlobj.h>
#include "workspace_startup.hpp"
#include "workspace_create.hpp"
#include "app_settings.hpp"
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
std::string utf8(const fs::path &path) {
    auto value = path.u8string();
    return {value.begin(), value.end()};
}
} // namespace

fs::path windowsLocalAppDataFolder() {
    PWSTR value = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &value)))
        throw LocalizedError(
            "windows.errors.windows_could_not_locate_the_local_application_data_folder");
    fs::path result(value);
    CoTaskMemFree(value);
    return result;
}

bool emptyWorkspace(const fs::path &workspace) {
    if (!workspace.is_absolute() || workspace.filename().empty() ||
        !fs::is_directory(workspace.parent_path()))
        return false;
    const DWORD attributes = GetFileAttributesW(workspace.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    return fs::is_empty(workspace);
}

void createEmptyWorkspace(const fs::path &source, const fs::path &workspace) {
    if (!emptyWorkspace(workspace))
        throw LocalizedError("windows.errors.the_default_retro_canvas_folder_already_exists_but_is_"
                             "not_a_valid_work");
    const DWORD attributes = GetFileAttributesW(workspace.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && !RemoveDirectoryW(workspace.c_str()))
        throw LocalizedError("windows.errors.the_default_workspace_folder_could_not_be_checked");
    createDesignerWorkspace(source, workspace);
}

fs::path initializeFirstWorkspace(const fs::path &source, const fs::path &localAppData,
                                  const fs::path &settingsFile, const fs::path &home) {
    const auto workspace = localAppData / L"Retro-Canvas";
    std::error_code ec;
    auto status = fs::symlink_status(workspace, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        throw LocalizedError("windows.errors.the_default_workspace_folder_could_not_be_checked");
    if (emptyWorkspace(workspace))
        createEmptyWorkspace(source, workspace);
    else if (fs::is_directory(status))
        recoverDesignerWorkspace(workspace);
    if (!validDesignerWorkspace(workspace))
        throw LocalizedError("windows.errors.the_default_retro_canvas_folder_already_exists_but_is_"
                             "not_a_valid_work");
    auto settings = readAppSettings(settingsFile, home);
    settings["workspace"] = utf8(workspace);
    settings["test_sessions"] = utf8(workspace / L"testing");
    settings["screenshots"] = utf8(workspace / L"screenshots");
    createAppSettings(settingsFile, settings);
    return workspace;
}
