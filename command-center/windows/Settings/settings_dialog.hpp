#pragma once
#include <functional>
#include <nlohmann/json.hpp>
#include <winrt/Microsoft.UI.Xaml.h>
#include "../localization.hpp"
#include "../Runtime/console_integration.hpp"

void showSettingsDialog(const winrt::Microsoft::UI::Xaml::Window &window,
                        const nlohmann::json &initial,
                        const std::function<void(const nlohmann::json &)> &save,
                        const std::function<void()> &updateWorkspace, const LocalizedText &text,
                        const ConsoleIntegrationTools &consoleTools);
