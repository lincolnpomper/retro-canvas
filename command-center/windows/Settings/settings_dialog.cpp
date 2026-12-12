#define NOMINMAX
#include <windows.h>
#include <shobjidl.h>
#undef GetCurrentTime
#include <filesystem>
#include <string>
#include <vector>
#include <memory>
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
                            {"retroarch_cores", "ui.retroarch_cores", true, true}};

struct ConsoleRow {
    TextBox name{nullptr}, host{nullptr};
    ComboBox model{nullptr};
    bool removed = false;
};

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
    TabView tabs;
    tabs.IsAddTabButtonVisible(false);
    TabViewItem pathsTab;
    pathsTab.Header(box_value(text("settings.paths")));
    pathsTab.IsClosable(false);
    ScrollViewer pathScroller;
    pathScroller.MaxHeight(460);
    pathScroller.Content(content);
    pathsTab.Content(pathScroller);
    tabs.TabItems().Append(pathsTab);

    StackPanel consoles;
    consoles.Spacing(10);
    auto rows = std::make_shared<std::vector<std::shared_ptr<ConsoleRow>>>();
    auto appendConsole = [consoles, rows, text](const nlohmann::json &value) {
        auto row = std::make_shared<ConsoleRow>();
        StackPanel group;
        group.Spacing(4);
        row->name = TextBox();
        row->name.Header(box_value(text("settings.console_name")));
        row->name.Text(to_hstring(value.value("name", std::string())));
        row->host = TextBox();
        row->host.Header(box_value(text("settings.console_address")));
        row->host.Text(to_hstring(value.value("host", std::string())));
        row->model = ComboBox();
        row->model.Header(box_value(text("settings.console_model")));
        row->model.Items().Append(box_value(L"RG DS Plus"));
        row->model.Items().Append(box_value(L"RG DS"));
        row->model.SelectedIndex(value.value("model", std::string("rg-ds-plus")) == "rg-ds" ? 1
                                                                                            : 0);
        Button remove;
        remove.Content(box_value(text("settings.remove_console")));
        remove.Click([row, group](auto &&, auto &&) {
            row->removed = true;
            group.Visibility(Visibility::Collapsed);
        });
        group.Children().Append(row->name);
        group.Children().Append(row->model);
        group.Children().Append(row->host);
        group.Children().Append(remove);
        consoles.Children().Append(group);
        rows->push_back(row);
    };
    for (const auto &console : initial.at("consoles"))
        appendConsole(console);
    Button add;
    add.Content(box_value(text("settings.add_console")));
    add.Click(
        [appendConsole](auto &&, auto &&) { appendConsole(nlohmann::json{{"model", "rg-ds"}}); });
    StackPanel consoleContent;
    consoleContent.Spacing(10);
    consoleContent.Children().Append(add);
    consoleContent.Children().Append(consoles);
    ScrollViewer consoleScroller;
    consoleScroller.MaxHeight(460);
    consoleScroller.Content(consoleContent);
    TabViewItem consolesTab;
    consolesTab.Header(box_value(text("settings.consoles")));
    consolesTab.IsClosable(false);
    consolesTab.Content(consoleScroller);
    tabs.TabItems().Append(consolesTab);

    StackPanel advancedPanel;
    advancedPanel.Spacing(12);
    TextBlock advanced;
    advanced.Text(text("workspace.advanced"));
    advanced.FontSize(18);
    advancedPanel.Children().Append(advanced);
    TextBlock advancedDescription;
    advancedDescription.Text(text("workspace.advanced_description"));
    advancedDescription.TextWrapping(TextWrapping::Wrap);
    advancedPanel.Children().Append(advancedDescription);
    Button update;
    update.Content(box_value(text("message.update_workspace")));
    update.Click([updateWorkspace](auto &&, auto &&) { updateWorkspace(); });
    advancedPanel.Children().Append(update);
    TabViewItem advancedTab;
    advancedTab.Header(box_value(text("workspace.advanced")));
    advancedTab.IsClosable(false);
    advancedTab.Content(advancedPanel);
    tabs.TabItems().Append(advancedTab);
    tabs.SelectedIndex(0);
    StackPanel dialogContent;
    dialogContent.Width(480);
    dialogContent.Spacing(8);
    dialogContent.Children().Append(tabs);
    dialogContent.Children().Append(error);
    dialog.Content(dialogContent);
    dialog.PrimaryButtonClick(
        [inputs, rows, initial, save, error, text](ContentDialog const &,
                                                   ContentDialogButtonClickEventArgs const &args) {
            try {
                auto values = initial;
                for (size_t i = 0; i < inputs.size(); ++i)
                    values[fields[i].key] = to_string(inputs[i].Text());
                values["consoles"] = nlohmann::json::array();
                for (const auto &row : *rows) {
                    if (row->removed)
                        continue;
                    values["consoles"].push_back(
                        {{"name", to_string(row->name.Text())},
                         {"host", to_string(row->host.Text())},
                         {"model", row->model.SelectedIndex() == 1 ? "rg-ds" : "rg-ds-plus"}});
                }
                bool selectedFound = false;
                for (const auto &console : values["consoles"])
                    if (console.at("host") == values.at("console_host"))
                        selectedFound = true;
                if (!selectedFound && !values["consoles"].empty())
                    values["console_host"] = values["consoles"][0].at("host");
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
