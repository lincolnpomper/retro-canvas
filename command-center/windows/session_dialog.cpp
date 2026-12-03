#include "session_dialog.hpp"
#include "session_list.hpp"
#include "session_recycle.hpp"
#include <windows.h>
#include <shellapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
static TextBlock textBlock(const std::wstring& text) { TextBlock t; t.Text(text); t.TextWrapping(TextWrapping::Wrap); return t; }
void showSessionDialog(const Window& window, const std::filesystem::path& root, const std::wstring& gameId,
                       const std::wstring& title, const std::function<bool()>& gameRunning) {
    auto sessions = listSavedSessions(root, gameId, gameRunning());
    ContentDialog dialog; dialog.XamlRoot(window.Content().XamlRoot());
    dialog.Title(box_value(L"Test sessions — " + title)); dialog.CloseButtonText(L"Close");
    if (!sessions.empty()) { dialog.PrimaryButtonText(L"Delete"); dialog.SecondaryButtonText(L"Delete permanently"); }
    StackPanel panel; panel.Spacing(10); panel.Width(480);
    panel.Children().Append(textBlock(L"Sessions contain copies of game files. Only inactive sessions can be removed. Move them to the Recycle Bin, or choose permanent deletion when recycling is unavailable."));
    if (sessions.empty()) panel.Children().Append(textBlock(L"No saved sessions for this game."));
    std::vector<CheckBox> boxes;
    for (const auto& session : sessions) {
        StackPanel row; row.Spacing(4);
        CheckBox select; select.Content(box_value(session.path.filename().wstring()));
        select.IsEnabled(session.activity == SessionActivity::inactive); row.Children().Append(select); boxes.push_back(select);
        row.Children().Append(textBlock(session.hasSave ? L"Save available" : L"No save"));
        row.Children().Append(textBlock(session.activity == SessionActivity::active ? L"RetroArch process is running" : session.activity == SessionActivity::inactive ? L"RetroArch process is not running" : L"Activity could not be determined"));
        Button open; open.Content(box_value(L"Show in File Explorer"));
        open.Click([path = session.path](auto&&, auto&&) { ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL); });
        row.Children().Append(open); panel.Children().Append(row);
    }
    ScrollViewer scroll; scroll.MaxHeight(480); scroll.Content(panel); dialog.Content(scroll);
    auto remove = [root, gameId, sessions, boxes, gameRunning](bool permanent, ContentDialogButtonClickEventArgs const& args) {
        std::vector<SavedSessionInfo> selected;
        for (size_t i = 0; i < boxes.size(); ++i) if (boxes[i].IsChecked().Value()) selected.push_back(sessions[i]);
        if (selected.empty()) { args.Cancel(true); MessageBoxW(GetActiveWindow(), L"Select at least one inactive session.", L"Test sessions", MB_OK | MB_ICONINFORMATION); return; }
        const auto message = permanent
            ? L"Permanently delete " + std::to_wstring(selected.size()) + L" selected session(s), including copied saves?\n\nThey will not be moved to the Recycle Bin and cannot be restored from it."
            : L"Move " + std::to_wstring(selected.size()) + L" selected session(s), including any copied saves, to the Recycle Bin?";
        if (MessageBoxW(GetActiveWindow(), message.c_str(), permanent ? L"Delete test sessions permanently?" : L"Move test sessions?", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) { args.Cancel(true); return; }
        try { recycleSessions(root, gameId, selected, gameRunning, permanent ? deleteSessionPermanently : moveSessionToRecycleBin, permanent ? "deleted" : "moved"); }
        catch (const std::exception& e) {
            args.Cancel(true);
            auto error = to_hstring(e.what()); MessageBoxW(GetActiveWindow(), error.c_str(), L"Could not remove sessions", MB_OK | MB_ICONERROR);
        }
    };
    dialog.PrimaryButtonClick([remove](auto const&, ContentDialogButtonClickEventArgs const& args) { remove(false, args); });
    dialog.SecondaryButtonClick([remove](auto const&, ContentDialogButtonClickEventArgs const& args) { remove(true, args); });
    dialog.ShowAsync();
}
