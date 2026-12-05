#include "session_actions.hpp"
#include "session_dialog.hpp"
#include "app_settings.hpp"

void showGameSessions(const winrt::Microsoft::UI::Xaml::Window& window,
                      const std::filesystem::path& settingsFile, const std::filesystem::path& home,
                      const std::wstring& gameId, const std::wstring& title,
                      const std::function<bool()>& gameRunning, const LocalizedText& text) {
    const auto settings = readAppSettings(settingsFile, home);
    const auto folder = std::filesystem::u8path(settings.at("test_sessions").get<std::string>());
    showSessionDialog(window, folder, gameId, title, gameRunning, text);
}
