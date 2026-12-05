#include "workspace_actions.hpp"
#include "workspace_startup.hpp"
#include "app_settings.hpp"
#include <utility>
#include <winrt/Windows.Foundation.h>

namespace fs = std::filesystem;

WorkspaceStartupState WorkspaceActions::initialize(fs::path initialRoot,
    const std::function<fs::path()>& settingsFile, const std::function<fs::path()>& home) const {
    WorkspaceStartupState state{std::move(initialRoot), {}};
    try {
        const auto file = settingsFile();
        if (fs::exists(file)) {
            const auto settings = readAppSettings(file, home());
            auto configured = fs::u8path(settings.at("workspace").get<std::string>());
            try { if (fs::is_directory(configured)) recoverDesignerWorkspace(configured); }
            catch (const std::exception& error) {
                state.warning = format({"windows.workspace.recover_failed", false, {{"error", winrt::to_string(winrt::hstring(displayException(error)))}}});
                configured.clear();
            }
            if (!configured.empty() && validDesignerWorkspace(configured)) state.root = std::move(configured);
            else if (state.warning.empty())
                state.warning = packaged ? text("windows.workspace.unavailable", L"windows.workspace.unavailable") : text("windows.workspace.unavailable_dev", L"windows.workspace.unavailable_dev");
        } else if (packaged) {
            fs::path localData;
            try {
                localData = windowsLocalAppDataFolder();
                auto source = workspaceTemplate();
                state.root = initializeFirstWorkspace(source.path(), localData, file, home());
            } catch (const std::exception& error) {
                reportFailure(localData.empty() ? fs::path{} : localData / L"Retro-Canvas", error);
                state.warning = format({"windows.workspace.setup_failed", false, {{"error", winrt::to_string(winrt::hstring(displayException(error)))}}});
            }
        }
    } catch (...) {
        state.warning = packaged ? text("windows.workspace.settings_unreadable", L"windows.workspace.settings_unreadable") : text("windows.workspace.settings_unreadable_dev", L"windows.workspace.settings_unreadable_dev");
    }
    if (!state.root.empty()) {
        try { offerUpdate(state.root); }
        catch (const std::exception& error) {
            state.warning = format({"windows.workspace.update_failed", false, {{"error", winrt::to_string(winrt::hstring(displayException(error)))}}});
        }
    }
    return state;
}
