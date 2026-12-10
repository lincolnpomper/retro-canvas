#define NOMINMAX
#include "../localized_error.hpp"
#include <windows.h>
#include "workspace_actions.hpp"
#include "workspace_startup.hpp"
#include "../localization.hpp"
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
            if (validDesignerWorkspace(candidate))
                return candidate;
            auto parent = candidate.parent_path();
            if (parent == candidate)
                break;
            candidate = std::move(parent);
        }
    }
    std::error_code ec;
    auto current = fs::current_path(ec);
    if (!ec && validDesignerWorkspace(current))
        return current;
    return {};
}

std::wstring WorkspaceActions::errorDetail(const char *detail) const {
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, detail, -1, nullptr, 0);
    UINT codePage = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    if (!length) {
        codePage = CP_ACP;
        flags = 0;
        length = MultiByteToWideChar(codePage, flags, detail, -1, nullptr, 0);
    }
    if (!length)
        return text("workspace.unknown_error", L"workspace.unknown_error");
    std::wstring result(length, L'\0');
    if (!MultiByteToWideChar(codePage, flags, detail, -1, result.data(), length))
        return text("workspace.unknown_error", L"workspace.unknown_error");
    result.resize(length - 1);
    return result;
}

std::wstring WorkspaceActions::displayException(const std::exception &error) const {
    return localizedException(
        error, [this](const char *key) { return text(key, winrt::to_hstring(key).c_str()); },
        [this](const std::string &value) { return errorDetail(value.c_str()); });
}

std::string WorkspaceActions::packagedContentId() const {
    std::string content, extra;
    std::ifstream input(toolRoot / L"WorkspaceContentID.txt", std::ios::binary);
    if (!(input >> content) || (input >> extra) || content.size() != 64 ||
        content.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw LocalizedError(
            "windows.errors.the_packaged_workspace_content_identifier_is_missing_or_invalid");
    return content;
}

WorkspaceTemplate WorkspaceActions::workspaceTemplate() const {
    if (packaged)
        return WorkspaceTemplate(toolRoot / L"workspace-template.zip", packagedContentId());
    return WorkspaceTemplate(toolRoot);
}

void WorkspaceActions::reportFailure(const fs::path &workspace, const std::exception &error) const {
    const auto *update = dynamic_cast<const WorkspaceUpdateError *>(&error);
    const char *key = "workspace.install_failed_before_update";
    if (update) {
        key = !update->backup().empty()
                  ? "workspace.install_failed_backup"
                  : (update->incomplete() ? "workspace.install_failed_partial"
                                          : "workspace.install_failed_unchanged");
    }
    std::map<std::string, std::string> parameters{
        {"error", to_string(hstring(displayException(error)))}};
    if (update && !update->backup().empty())
        parameters["path"] = to_string(hstring(update->backup().wstring()));
    auto message = format({key, false, parameters});
    try {
        const auto directory = logDirectory();
        fs::create_directories(directory);
        std::ofstream log(directory / L"workspace.log", std::ios::binary | std::ios::app);
        if (!log)
            throw LocalizedError("windows.errors.cannot_open_workspace_log");
        SYSTEMTIME now{};
        GetSystemTime(&now);
        char timestamp[32]{};
        std::snprintf(timestamp, sizeof(timestamp), "%04u-%02u-%02uT%02u:%02u:%02uZ",
                      static_cast<unsigned>(now.wYear), static_cast<unsigned>(now.wMonth),
                      static_cast<unsigned>(now.wDay), static_cast<unsigned>(now.wHour),
                      static_cast<unsigned>(now.wMinute), static_cast<unsigned>(now.wSecond));
        const nlohmann::json entry{{"timestamp", timestamp},
                                   {"workspace", to_string(hstring(workspace.wstring()))},
                                   {"message", to_string(hstring(message))}};
        log << entry.dump() << '\n';
        log.flush();
        if (!log)
            throw LocalizedError("windows.errors.cannot_write_workspace_log");
    } catch (const std::exception &logError) {
        const auto detail = text("workspace.log_failed", L"workspace.log_failed");
        OutputDebugStringA(logError.what());
        message += L"\n\n" + detail;
    }
    const auto title = text("workspace.install_failed_title", L"workspace.install_failed_title");
    MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
}

[[noreturn]] void WorkspaceActions::fail(const fs::path &workspace,
                                         const std::exception &error) const {
    reportFailure(workspace, error);
    throw std::runtime_error(to_string(hstring(displayException(error))));
}

void WorkspaceActions::offerUpdate(const fs::path &workspace) const {
    if (!packaged)
        return;
    try {
        const auto content = packagedContentId();
        if (!workspaceUpdateAvailableForContent(content, workspace))
            return;
        const auto message = format({"windows.workspace.update_prompt",
                                     false,
                                     {{"path", to_string(hstring(workspace.wstring()))}}});
        const auto title =
            text("windows.workspace.update_title", L"windows.workspace.update_title");
        if (MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(),
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            dismissWorkspaceUpdate(content, workspace);
            return;
        }
        if (toolsBusy())
            throw LocalizedError(
                "windows.errors.close_workshop_and_game_tests_before_updating_the_workspace");
        auto source = workspaceTemplate();
        updateDesignerWorkspace(source.path(), workspace);
        DeleteFileW((workspace / L".retro-canvas-dismissed-update.json").c_str());
    } catch (const std::exception &error) {
        fail(workspace, error);
    }
}

bool WorkspaceActions::updateManually(const fs::path &workspace) const {
    try {
        if (workspace.empty())
            throw LocalizedError("workspace.no_active");
        if (!packaged)
            throw LocalizedError("windows.workspace.development_update_unavailable");
        if (toolsBusy())
            throw LocalizedError(
                "windows.errors.close_workshop_and_game_tests_before_updating_the_workspace");
        const auto content = packagedContentId();
        if (!workspaceUpdateAvailableForContent(content, workspace, true)) {
            MessageBoxW(
                GetActiveWindow(), text("workspace.no_update", L"workspace.no_update").c_str(),
                text("windows.workspace.update_title", L"windows.workspace.update_title").c_str(),
                MB_OK | MB_ICONINFORMATION);
            return false;
        }
        const auto message = format({"windows.workspace.update_prompt",
                                     false,
                                     {{"path", to_string(hstring(workspace.wstring()))}}});
        const auto title =
            text("windows.workspace.update_title", L"windows.workspace.update_title");
        if (MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(),
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            dismissWorkspaceUpdate(content, workspace);
            return false;
        }
        auto source = workspaceTemplate();
        updateDesignerWorkspace(source.path(), workspace);
        const auto decision = workspace / L".retro-canvas-dismissed-update.json";
        if (!DeleteFileW(decision.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
            OutputDebugStringW(L"Could not remove the dismissed workspace update marker.\n");
            MessageBoxW(GetActiveWindow(),
                        text("windows.workspace.marker_cleanup_failed",
                             L"windows.workspace.marker_cleanup_failed")
                            .c_str(),
                        title.c_str(), MB_OK | MB_ICONWARNING);
        }
        return true;
    } catch (const std::exception &error) {
        fail(workspace, error);
    }
}

void WorkspaceActions::prepareForSettings(const fs::path &workspace,
                                          const fs::path &current) const {
    if (!workspace.is_absolute())
        throw LocalizedError("windows.errors.workspace_must_be_an_absolute_path");
    if (current != workspace && toolsRunning())
        throw LocalizedError(
            "windows.errors.close_the_workshop_and_game_test_before_changing_workspace");
    if (fs::is_directory(workspace)) {
        if (toolsRunning()) {
            if (fs::exists(workspace / L".retro-canvas-update.json"))
                throw LocalizedError(
                    "windows.errors.close_workshop_and_game_tests_before_recovering_the_workspace");
        } else
            recoverDesignerWorkspace(workspace);
    }
    if (!validDesignerWorkspace(workspace)) {
        if (packaged && emptyWorkspace(workspace)) {
            try {
                auto source = workspaceTemplate();
                createEmptyWorkspace(source.path(), workspace);
            } catch (const std::exception &error) {
                fail(workspace, error);
            }
            return;
        }
        if (fs::exists(workspace)) {
            if (!packaged || !fs::is_directory(workspace))
                throw LocalizedError("windows.errors.the_selected_folder_is_not_a_workspace_choose_"
                                     "an_existing_workspace_or");
            const auto message = format({"workspace.unrecognized",
                                         false,
                                         {{"path", to_string(hstring(workspace.wstring()))}}});
            if (MessageBoxW(
                    GetActiveWindow(), message.c_str(),
                    text("windows.workspace.create_title", L"windows.workspace.create_title")
                        .c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
                throw LocalizedError(
                    "windows.errors.workspace_creation_cancelled_settings_were_not_saved");
            if (toolsBusy())
                throw LocalizedError(
                    "windows.errors.close_workshop_and_game_tests_before_updating_the_workspace");
            try {
                auto source = workspaceTemplate();
                updateDesignerWorkspace(source.path(), workspace, true);
            } catch (const std::exception &error) {
                fail(workspace, error);
            }
            return;
        }
        const auto message = format({"windows.workspace.create_prompt",
                                     false,
                                     {{"path", to_string(hstring(workspace.wstring()))}}});
        const auto title =
            text("windows.workspace.create_title", L"windows.workspace.create_title");
        if (MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(),
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            throw LocalizedError(
                "windows.errors.workspace_creation_cancelled_settings_were_not_saved");
        try {
            auto source = workspaceTemplate();
            createDesignerWorkspace(source.path(), workspace);
        } catch (const std::exception &error) {
            fail(workspace, error);
        }
        if (!validDesignerWorkspace(workspace))
            throw LocalizedError(
                "windows.errors.created_workspace_could_not_be_validated_settings_were_not_saved");
    }
    offerUpdate(workspace);
}
