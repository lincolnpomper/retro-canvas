#define NOMINMAX
#include <windows.h>
#include "workspace_actions.hpp"
#include <cstdio>
#include <fstream>
#include <map>
#include <vector>
#include <nlohmann/json.hpp>
#include <winrt/Windows.Foundation.h>

namespace fs = std::filesystem;
using winrt::hstring;
using winrt::to_string;

fs::path WorkspaceActions::findDevelopmentWorkspace() {
    std::vector<wchar_t> path(32768);
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size && size < path.size()) {
        auto candidate = fs::path(std::wstring(path.data(), size)).parent_path();
        while (!candidate.empty()) {
            if (validDesignerWorkspace(candidate)) return candidate;
            auto parent = candidate.parent_path();
            if (parent == candidate) break;
            candidate = std::move(parent);
        }
    }
    std::error_code ec;
    auto current = fs::current_path(ec);
    if (!ec && validDesignerWorkspace(current)) return current;
    return {};
}

std::wstring WorkspaceActions::errorDetail(const char* detail) const {
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, detail, -1, nullptr, 0);
    UINT codePage = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    if (!length) {
        codePage = CP_ACP; flags = 0;
        length = MultiByteToWideChar(codePage, flags, detail, -1, nullptr, 0);
    }
    if (!length) return text("workspace.unknown_error", L"workspace.unknown_error");
    std::wstring result(length, L'\0');
    if (!MultiByteToWideChar(codePage, flags, detail, -1, result.data(), length))
        return text("workspace.unknown_error", L"workspace.unknown_error");
    result.resize(length - 1);
    return result;
}

std::string WorkspaceActions::packagedContentId() const {
    std::string content, extra;
    std::ifstream input(toolRoot / L"WorkspaceContentID.txt", std::ios::binary);
    if (!(input >> content) || (input >> extra) || content.size() != 64 ||
        content.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw std::runtime_error("The packaged workspace content identifier is missing or invalid.");
    return content;
}

WorkspaceTemplate WorkspaceActions::workspaceTemplate() const {
    if (packaged) return WorkspaceTemplate(toolRoot / L"workspace-template.zip", packagedContentId());
    return WorkspaceTemplate(toolRoot);
}

void WorkspaceActions::reportFailure(const fs::path& workspace, const std::exception& error) const {
    const auto* update = dynamic_cast<const WorkspaceUpdateError*>(&error);
    const char* key = "workspace.install_failed_before_update";
    if (update) {
        key = !update->backup().empty() ? "workspace.install_failed_backup" :
            (update->incomplete() ? "workspace.install_failed_partial" : "workspace.install_failed_unchanged");
    }
    std::map<std::string, std::string> parameters{{"error", to_string(hstring(errorDetail(error.what())))}};
    if (update && !update->backup().empty())
        parameters["path"] = to_string(hstring(update->backup().wstring()));
    auto message = format({key, false, parameters});
    try {
        const auto directory = logDirectory();
        fs::create_directories(directory);
        std::ofstream log(directory / L"workspace.log", std::ios::binary | std::ios::app);
        if (!log) throw std::runtime_error("Cannot open workspace log.");
        SYSTEMTIME now{}; GetSystemTime(&now);
        char timestamp[32]{};
        std::snprintf(timestamp, sizeof(timestamp), "%04u-%02u-%02uT%02u:%02u:%02uZ",
            static_cast<unsigned>(now.wYear), static_cast<unsigned>(now.wMonth), static_cast<unsigned>(now.wDay),
            static_cast<unsigned>(now.wHour), static_cast<unsigned>(now.wMinute), static_cast<unsigned>(now.wSecond));
        const nlohmann::json entry{{"timestamp", timestamp}, {"workspace", to_string(hstring(workspace.wstring()))},
            {"message", to_string(hstring(message))}};
        log << entry.dump() << '\n'; log.flush();
        if (!log) throw std::runtime_error("Cannot write workspace log.");
    } catch (const std::exception& logError) {
        const auto detail = text("workspace.log_failed", L"workspace.log_failed");
        OutputDebugStringA(logError.what());
        message += L"\n\n" + detail;
    }
    const auto title = text("workspace.install_failed_title", L"workspace.install_failed_title");
    MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
}

[[noreturn]] void WorkspaceActions::fail(const fs::path& workspace, const std::exception& error) const {
    reportFailure(workspace, error);
    throw std::runtime_error(to_string(hstring(errorDetail(error.what()))));
}

void WorkspaceActions::offerUpdate(const fs::path& workspace) const {
    if (!packaged) return;
    try {
        const auto content = packagedContentId();
        if (!workspaceUpdateAvailableForContent(content, workspace)) return;
        const auto message = L"Updated workspace content is available for:\n\n" + workspace.wstring() +
            L"\n\nUpdating replaces the profile and workshop folders. Their current contents will be saved in .retro-canvas-backups. Other files, including projects, sessions and screenshots, are kept.\n\nUpdate now?";
        if (MessageBoxW(GetActiveWindow(), message.c_str(), L"Update workspace?", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            dismissWorkspaceUpdate(content, workspace);
            return;
        }
        if (toolsBusy()) throw std::runtime_error("Close Workshop and game tests before updating the workspace.");
        auto source = workspaceTemplate();
        updateDesignerWorkspace(source.path(), workspace);
        DeleteFileW((workspace / L".retro-canvas-dismissed-update.json").c_str());
    } catch (const std::exception& error) {
        fail(workspace, error);
    }
}

void WorkspaceActions::prepareForSettings(const fs::path& workspace, const fs::path& current) const {
    if (!workspace.is_absolute()) throw std::runtime_error("Workspace must be an absolute path.");
    if (current != workspace && toolsRunning())
        throw std::runtime_error("Close the Workshop and game test before changing workspace.");
    if (fs::is_directory(workspace)) {
        if (toolsRunning()) {
            if (fs::exists(workspace / L".retro-canvas-update.json"))
                throw std::runtime_error("Close Workshop and game tests before recovering the workspace.");
        } else recoverDesignerWorkspace(workspace);
    }
    if (!validDesignerWorkspace(workspace)) {
        if (fs::exists(workspace)) throw std::runtime_error("The selected folder is not a workspace. Choose an existing workspace or a new folder path.");
        const auto message = L"Create a new workspace at:\n\n" + workspace.wstring() +
            L"\n\nGame profiles and Workshop sample data will be copied from the application template. Existing folders are never replaced.";
        if (MessageBoxW(GetActiveWindow(), message.c_str(), L"Create workspace?", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            throw std::runtime_error("Workspace creation cancelled; settings were not saved.");
        try {
            auto source = workspaceTemplate();
            createDesignerWorkspace(source.path(), workspace);
        } catch (const std::exception& error) {
            fail(workspace, error);
        }
        if (!validDesignerWorkspace(workspace)) throw std::runtime_error("Created workspace could not be validated. Settings were not saved.");
    }
    offerUpdate(workspace);
}
