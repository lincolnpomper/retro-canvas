#include "workspace_actions.hpp"
#include "workspace_startup.hpp"
#include "app_settings.hpp"
#include <windows.h>
#include <utility>
#include <winrt/Windows.Foundation.h>

namespace fs = std::filesystem;

WorkspaceStartupState WorkspaceActions::initialize(fs::path initialRoot,
                                                   const std::function<fs::path()> &settingsFile,
                                                   const std::function<fs::path()> &home) const {
    WorkspaceStartupState state{std::move(initialRoot), {}};
    try {
        const auto file = settingsFile();
        if (fs::exists(file)) {
            const auto settings = readAppSettings(file, home());
            auto configured = fs::u8path(settings.at("workspace").get<std::string>());
            try {
                if (fs::is_directory(configured))
                    recoverDesignerWorkspace(configured);
                if (packaged && !validDesignerWorkspace(configured)) {
                    if (emptyWorkspace(configured)) {
                        auto source = workspaceTemplate();
                        createEmptyWorkspace(source.path(), configured);
                    } else if (fs::is_directory(configured)) {
                        const auto message = format(
                            {"workspace.unrecognized",
                             false,
                             {{"path", winrt::to_string(winrt::hstring(configured.wstring()))}}});
                        if (MessageBoxW(GetActiveWindow(), message.c_str(),
                                        text("windows.workspace.create_title",
                                             L"windows.workspace.create_title")
                                            .c_str(),
                                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
                            if (toolsBusy())
                                throw std::runtime_error(
                                    "Close Workshop and game tests before updating the workspace.");
                            auto source = workspaceTemplate();
                            updateDesignerWorkspace(source.path(), configured, true);
                        }
                    }
                }
            } catch (const std::exception &error) {
                state.warning = format(
                    {"windows.workspace.recover_failed",
                     false,
                     {{"error", winrt::to_string(winrt::hstring(displayException(error)))}}});
                configured.clear();
            }
            if (!configured.empty() && validDesignerWorkspace(configured))
                state.root = std::move(configured);
            else if (state.warning.empty())
                state.warning = packaged ? text("windows.workspace.unavailable",
                                                L"windows.workspace.unavailable")
                                         : text("windows.workspace.unavailable_dev",
                                                L"windows.workspace.unavailable_dev");
        } else if (packaged) {
            fs::path localData;
            try {
                localData = windowsLocalAppDataFolder();
                const auto workspace = localData / L"Retro-Canvas";
                if (fs::is_directory(workspace) && !emptyWorkspace(workspace) &&
                    !validDesignerWorkspace(workspace)) {
                    const auto message =
                        format({"workspace.unrecognized",
                                false,
                                {{"path", winrt::to_string(winrt::hstring(workspace.wstring()))}}});
                    if (MessageBoxW(GetActiveWindow(), message.c_str(),
                                    text("windows.workspace.create_title",
                                         L"windows.workspace.create_title")
                                        .c_str(),
                                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
                        state.warning =
                            text("windows.workspace.unavailable", L"windows.workspace.unavailable");
                        return state;
                    }
                    if (toolsBusy())
                        throw std::runtime_error(
                            "Close Workshop and game tests before updating the workspace.");
                    auto source = workspaceTemplate();
                    updateDesignerWorkspace(source.path(), workspace, true);
                }
                auto source = workspaceTemplate();
                state.root = initializeFirstWorkspace(source.path(), localData, file, home());
            } catch (const std::exception &error) {
                reportFailure(localData.empty() ? fs::path{} : localData / L"Retro-Canvas", error);
                state.warning = format(
                    {"windows.workspace.setup_failed",
                     false,
                     {{"error", winrt::to_string(winrt::hstring(displayException(error)))}}});
            }
        }
    } catch (...) {
        state.warning = packaged ? text("windows.workspace.settings_unreadable",
                                        L"windows.workspace.settings_unreadable")
                                 : text("windows.workspace.settings_unreadable_dev",
                                        L"windows.workspace.settings_unreadable_dev");
    }
    if (!state.root.empty()) {
        try {
            offerUpdate(state.root);
        } catch (const std::exception &error) {
            state.warning =
                format({"windows.workspace.update_failed",
                        false,
                        {{"error", winrt::to_string(winrt::hstring(displayException(error)))}}});
        }
    }
    return state;
}
