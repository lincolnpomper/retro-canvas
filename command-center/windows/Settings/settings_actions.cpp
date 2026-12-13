#include "settings_actions.hpp"
#include "app_settings.hpp"
#include "settings_dialog.hpp"
#include <utility>
#include <winrt/Windows.Foundation.h>

namespace fs = std::filesystem;
using winrt::to_string;

void showAppSettings(const winrt::Microsoft::UI::Xaml::Window &window, const fs::path &settingsFile,
                     const fs::path &home, std::function<fs::path()> currentWorkspace,
                     std::function<void(const fs::path &, const fs::path &)> prepareWorkspace,
                     std::function<void(fs::path)> settingsSaved,
                     std::function<void()> updateWorkspace, const LocalizedText &text,
                     const ConsoleIntegrationTools &consoleTools) {
    auto values = readAppSettings(settingsFile, home);
    const auto current = currentWorkspace();
    if (!fs::exists(settingsFile) && !current.empty())
        values["workspace"] = to_string(current.wstring());
    showSettingsDialog(
        window, values,
        [settingsFile, currentWorkspace = std::move(currentWorkspace),
         prepareWorkspace = std::move(prepareWorkspace),
         settingsSaved = std::move(settingsSaved)](const nlohmann::json &updated) {
            auto workspace = fs::u8path(updated.at("workspace").get<std::string>());
            prepareWorkspace(workspace, currentWorkspace());
            writeAppSettings(settingsFile, updated);
            settingsSaved(std::move(workspace));
        },
        updateWorkspace, text, consoleTools);
}
