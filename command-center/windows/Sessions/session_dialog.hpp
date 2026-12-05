#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <winrt/Microsoft.UI.Xaml.h>
void showSessionDialog(const winrt::Microsoft::UI::Xaml::Window& window, const std::filesystem::path& root,
                       const std::wstring& gameId, const std::wstring& title, const std::function<bool()>& gameRunning);
