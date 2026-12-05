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
                state.warning = L"Could not recover the configured workspace: " + std::wstring(winrt::to_hstring(error.what()).c_str());
                configured.clear();
            }
            if (!configured.empty() && validDesignerWorkspace(configured)) state.root = std::move(configured);
            else if (state.warning.empty())
                state.warning = packaged ? L"The configured workspace is unavailable. Open Settings to choose another folder." : L"The configured workspace is unavailable; the development workspace is being used. Open Settings to correct it.";
        } else if (packaged) {
            fs::path localData;
            try {
                localData = windowsLocalAppDataFolder();
                auto source = workspaceTemplate();
                state.root = initializeFirstWorkspace(source.path(), localData, file, home());
            } catch (const std::exception& error) {
                reportFailure(localData.empty() ? fs::path{} : localData / L"Retro-Canvas", error);
                state.warning = L"Could not set up the workspace: " + errorDetail(error.what()) + L" Open Settings to choose or create a workspace.";
            }
        }
    } catch (...) {
        state.warning = packaged ? L"Settings could not be read. Open Settings for details." : L"Settings could not be read; the development workspace is being used. Open Settings for details.";
    }
    if (!state.root.empty()) {
        try { offerUpdate(state.root); }
        catch (const std::exception& error) {
            state.warning = L"Could not update workspace: " + std::wstring(winrt::to_hstring(error.what()).c_str());
        }
    }
    return state;
}
