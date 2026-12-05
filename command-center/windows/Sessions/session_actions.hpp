#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <winrt/Microsoft.UI.Xaml.h>
#include "../localization.hpp"

void showGameSessions(const winrt::Microsoft::UI::Xaml::Window& window,
                      const std::filesystem::path& settingsFile, const std::filesystem::path& home,
                      const std::wstring& gameId, const std::wstring& title,
                      const std::function<bool()>& gameRunning, const LocalizedText& text);
