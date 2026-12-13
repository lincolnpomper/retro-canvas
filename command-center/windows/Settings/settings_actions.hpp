#pragma once
#include <filesystem>
#include <functional>
#include <winrt/Microsoft.UI.Xaml.h>
#include "../localization.hpp"
#include "../Runtime/console_integration.hpp"

void showAppSettings(
    const winrt::Microsoft::UI::Xaml::Window &window, const std::filesystem::path &settingsFile,
    const std::filesystem::path &home, std::function<std::filesystem::path()> currentWorkspace,
    std::function<void(const std::filesystem::path &, const std::filesystem::path &)>
        prepareWorkspace,
    std::function<void(std::filesystem::path)> settingsSaved, std::function<void()> updateWorkspace,
    const LocalizedText &text, const ConsoleIntegrationTools &consoleTools);
