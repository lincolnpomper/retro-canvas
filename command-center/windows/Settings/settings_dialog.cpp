#define NOMINMAX
#include <windows.h>
#include <shobjidl.h>
#undef GetCurrentTime
#include <filesystem>
#include <string>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include "settings_dialog.hpp"

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace {
struct Field {
    const char *key;
    const char *label;
    bool browse;
    bool folder;
};

constexpr Field fields[] = {{"workspace", "ui.workspace", true, true},
                            {"test_sessions", "ui.test_sessions", true, true},
                            {"screenshots", "ui.screenshots", true, true},
                            {"retroarch", "ui.retroarch", true, false},
                            {"retroarch_cores", "ui.retroarch_cores", true, true},
                            {"console_host", "windows.settings.console_host", false, false}};

void browse(const TextBox &box, bool folder) {
    com_ptr<IFileOpenDialog> picker;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(picker.put()))))
        return;
    FILEOPENDIALOGOPTIONS options{};
    if (FAILED(picker->GetOptions(&options)) ||
        FAILED(picker->SetOptions(options | FOS_FORCEFILESYSTEM |
                                  (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST))))
        return;
    std::error_code ec;
    auto current = std::filesystem::path(box.Text().c_str());
    if (!folder)
        current = current.parent_path();
    if (std::filesystem::is_directory(current, ec)) {
        com_ptr<IShellItem> initial;
        if (SUCCEEDED(
                SHCreateItemFromParsingName(current.c_str(), nullptr, IID_PPV_ARGS(initial.put()))))
            picker->SetFolder(initial.get());
    }
    if (FAILED(picker->Show(GetActiveWindow())))
        return;
    com_ptr<IShellItem> item;
    PWSTR path = nullptr;
    if (FAILED(picker->GetResult(item.put())) ||
        FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        return;
    box.Text(path);
    CoTaskMemFree(path);
}
} // namespace

void showSettingsDialog(const Window &window, const nlohmann::json &initial,
                        const std::function<void(const nlohmann::json &)> &save,
                        const std::function<void()> &updateWorkspace, const LocalizedText &text) {
    ContentDialog dialog;
    dialog.XamlRoot(window.Content().XamlRoot());
    dialog.Title(box_value(text("ui.settings_2")));
    dialog.PrimaryButtonText(text("ui.save"));
    dialog.CloseButtonText(text("ui.cancel"));
    dialog.DefaultButton(ContentDialogButton::Primary);
    // Keep the dialog width independent of the focused TextBox's clear button
    // and the length of the paths displayed in each field.
    StackPanel content;
    content.Spacing(14);
    content.Width(480);
    TextBlock description;
    description.Text(text("windows.settings.description"));
    description.TextWrapping(TextWrapping::Wrap);
    content.Children().Append(description);
    TextBlock error;
    error.TextWrapping(TextWrapping::Wrap);
    error.Visibility(Visibility::Collapsed);
    content.Children().Append(error);
    std::vector<TextBox> inputs;
    for (const auto &field : fields) {
        StackPanel group;
        group.Spacing(5);
        TextBlock label;
        label.Text(text(field.label));
        group.Children().Append(label);
        Grid row;
        row.ColumnSpacing(8);
        ColumnDefinition valueColumn;
        valueColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        row.ColumnDefinitions().Append(valueColumn);
        if (field.browse) {
            ColumnDefinition browseColumn;
            browseColumn.Width(GridLengthHelper::Auto());
            row.ColumnDefinitions().Append(browseColumn);
        }
        TextBox input;
        input.Text(to_hstring(initial.at(field.key).get<std::string>()));
        input.VerticalContentAlignment(VerticalAlignment::Center);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(input, text(field.label));
        row.Children().Append(input);
        inputs.push_back(input);
        if (field.browse) {
            Button choose;
            choose.Content(box_value(text("windows.settings.browse")));
            choose.VerticalAlignment(VerticalAlignment::Center);
            choose.Click(
                [input, folder = field.folder](auto &&, auto &&) { browse(input, folder); });
            Grid::SetColumn(choose, 1);
            row.Children().Append(choose);
        }
        group.Children().Append(row);
        content.Children().Append(group);
    }
    Border separator;
    separator.Height(1);
    separator.Opacity(0.35);
    separator.Background(Media::SolidColorBrush(Windows::UI::Colors::Gray()));
    content.Children().Append(separator);
    TextBlock advanced;
    advanced.Text(text("workspace.advanced"));
    advanced.FontSize(18);
    content.Children().Append(advanced);
    TextBlock advancedDescription;
    advancedDescription.Text(text("workspace.advanced_description"));
    advancedDescription.TextWrapping(TextWrapping::Wrap);
    content.Children().Append(advancedDescription);
    Button update;
    update.Content(box_value(text("message.update_workspace")));
    update.Click([updateWorkspace](auto &&, auto &&) { updateWorkspace(); });
    content.Children().Append(update);
    ScrollViewer scroller;
    scroller.MaxHeight(540);
    scroller.Content(content);
    dialog.Content(scroller);
    dialog.PrimaryButtonClick(
        [inputs, initial, save, error, text](ContentDialog const &,
                                             ContentDialogButtonClickEventArgs const &args) {
            try {
                auto values = initial;
                for (size_t i = 0; i < inputs.size(); ++i)
                    values[fields[i].key] = to_string(inputs[i].Text());
                save(values);
            } catch (const std::exception &e) {
                args.Cancel(true);
                error.Text(formatLocalized(
                    text("windows.settings.not_saved"),
                    {{L"error", localizedException(e, text, [](const std::string &value) {
                          return std::wstring(to_hstring(value).c_str());
                      })}}));
                error.Visibility(Visibility::Visible);
            }
        });
    dialog.ShowAsync();
}
