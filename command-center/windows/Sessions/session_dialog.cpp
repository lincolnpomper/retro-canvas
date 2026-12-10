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

static TextBlock textBlock(const std::wstring &text) {
    TextBlock t;
    t.Text(text);
    t.TextWrapping(TextWrapping::Wrap);
    return t;
}

void showSessionDialog(const Window &window, const std::filesystem::path &root,
                       const std::wstring &gameId, const std::wstring &title,
                       const std::function<bool()> &gameRunning, const LocalizedText &text) {
    auto sessions = listSavedSessions(root, gameId, gameRunning());
    ContentDialog dialog;
    dialog.XamlRoot(window.Content().XamlRoot());
    dialog.Title(box_value(formatLocalized(text("windows.sessions.title"), {{L"game", title}})));
    dialog.CloseButtonText(text("ui.close"));
    if (!sessions.empty()) {
        dialog.PrimaryButtonText(text("windows.sessions.delete"));
        dialog.SecondaryButtonText(text("windows.sessions.delete_permanently"));
    }
    StackPanel panel;
    panel.Spacing(10);
    panel.Width(480);
    panel.Children().Append(textBlock(text("windows.sessions.description")));
    if (sessions.empty())
        panel.Children().Append(textBlock(text("windows.sessions.empty")));
    std::vector<CheckBox> boxes;
    for (const auto &session : sessions) {
        StackPanel row;
        row.Spacing(4);
        CheckBox select;
        select.Content(box_value(session.path.filename().wstring()));
        select.IsEnabled(session.activity == SessionActivity::inactive);
        row.Children().Append(select);
        boxes.push_back(select);
        row.Children().Append(textBlock(text(session.hasSave ? "windows.sessions.save_available"
                                                             : "windows.sessions.no_save")));
        row.Children().Append(textBlock(text(session.activity == SessionActivity::active
                                                 ? "windows.sessions.process_running"
                                             : session.activity == SessionActivity::inactive
                                                 ? "windows.sessions.process_stopped"
                                                 : "windows.sessions.activity_unknown")));
        Button open;
        open.Content(box_value(text("windows.sessions.show_in_explorer")));
        open.Click([path = session.path](auto &&, auto &&) {
            ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        });
        row.Children().Append(open);
        panel.Children().Append(row);
    }
    ScrollViewer scroll;
    scroll.MaxHeight(480);
    scroll.Content(panel);
    dialog.Content(scroll);
    auto remove = [root, gameId, sessions, boxes, gameRunning,
                   text](bool permanent, ContentDialogButtonClickEventArgs const &args) {
        std::vector<SavedSessionInfo> selected;
        for (size_t i = 0; i < boxes.size(); ++i)
            if (boxes[i].IsChecked().Value())
                selected.push_back(sessions[i]);
        if (selected.empty()) {
            args.Cancel(true);
            const auto message = text("windows.sessions.select_inactive");
            const auto title = text("ui.test_sessions");
            MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(),
                        MB_OK | MB_ICONINFORMATION);
            return;
        }
        const auto message = formatLocalized(
            text(permanent ? "windows.sessions.confirm_delete" : "windows.sessions.confirm_move"),
            {{L"count", std::to_wstring(selected.size())}});
        const auto title = text(permanent ? "windows.sessions.confirm_delete_title"
                                          : "windows.sessions.confirm_move_title");
        if (MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(),
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            args.Cancel(true);
            return;
        }
        try {
            recycleSessions(root, gameId, selected, gameRunning,
                            permanent ? deleteSessionPermanently : moveSessionToRecycleBin,
                            permanent ? "deleted" : "moved");
        } catch (const std::exception &e) {
            args.Cancel(true);
            const auto error = localizedException(e, text, [](const std::string &value) {
                return std::wstring(to_hstring(value).c_str());
            });
            const auto title = text("windows.sessions.remove_failed");
            MessageBoxW(GetActiveWindow(), error.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
        }
    };
    dialog.PrimaryButtonClick(
        [remove](auto const &, ContentDialogButtonClickEventArgs const &args) {
            remove(false, args);
        });
    dialog.SecondaryButtonClick(
        [remove](auto const &, ContentDialogButtonClickEventArgs const &args) {
            remove(true, args);
        });
    dialog.ShowAsync();
}
