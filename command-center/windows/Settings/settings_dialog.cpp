#define NOMINMAX
#include <windows.h>
#include <shobjidl.h>
#undef GetCurrentTime
#include <algorithm>
#include <filesystem>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <memory>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Microsoft.UI.Dispatching.h>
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
    Button connection{nullptr}, remove{nullptr};
    Microsoft::UI::Xaml::Controls::Primitives::ToggleButton integration{nullptr};
    TextBlock integrationMessage{nullptr};
    Microsoft::UI::Dispatching::DispatcherQueueTimer timer{nullptr};
    enum class Status {
        checking,
        enabled,
        disabled,
        stock_enabled,
        stock_disabled,
        unavailable
    } status = Status::checking;
    std::size_t revision = 0;
    bool busy = false;
    bool removed = false;
};

void updateConnectionButton(const std::shared_ptr<ConsoleRow> &row, const LocalizedText &text) {
    const bool checking = row->status == ConsoleRow::Status::checking;
    const bool unavailable = row->status == ConsoleRow::Status::unavailable;
    const char *message =
        checking                                      ? "settings.integration_checking"
        : unavailable                                 ? "settings.integration_unavailable"
        : row->status == ConsoleRow::Status::enabled  ? "settings.integration_status_enabled"
        : row->status == ConsoleRow::Status::disabled ? "settings.integration_status_disabled"
        : row->status == ConsoleRow::Status::stock_enabled
            ? "settings.integration_status_stock_enabled"
            : "settings.integration_status_stock_disabled";
    if (checking) {
        ProgressRing progress;
        progress.Width(16);
        progress.Height(16);
        progress.IsActive(true);
        row->connection.Content(progress);
    } else {
        row->connection.Content(SymbolIcon(unavailable ? Symbol::Important : Symbol::Link));
    }
    row->connection.IsEnabled(!checking && !row->busy && !row->host.Text().empty());
    ToolTipService::SetToolTip(row->connection, box_value(text(message)));
    Automation::AutomationProperties::SetName(row->connection,
                                              hstring(text("settings.integration_retry")));
    Automation::AutomationProperties::SetHelpText(row->connection, hstring(text(message)));
}

void updateIntegrationButton(const std::shared_ptr<ConsoleRow> &row, const LocalizedText &text) {
    const bool enabled = row->status == ConsoleRow::Status::enabled ||
                         row->status == ConsoleRow::Status::stock_enabled;
    const bool available = enabled || row->status == ConsoleRow::Status::disabled ||
                           row->status == ConsoleRow::Status::stock_disabled;
    if (row->status != ConsoleRow::Status::checking)
        row->integration.IsChecked(box_value(enabled).as<Windows::Foundation::IReference<bool>>());
    const auto label =
        text(enabled ? "settings.integration_disable" : "settings.integration_enable");
    row->integration.IsEnabled(available && !row->busy);
    ToolTipService::SetToolTip(row->integration, box_value(label));
    Automation::AutomationProperties::SetName(row->integration, hstring(label));
}

void checkIntegration(const std::shared_ptr<ConsoleRow> &row,
                      const Microsoft::UI::Dispatching::DispatcherQueue &dispatcher,
                      const ConsoleIntegrationTools &tools, const LocalizedText &text) {
    const auto host = std::wstring(row->host.Text());
    const auto revision = ++row->revision;
    row->status = ConsoleRow::Status::checking;
    updateConnectionButton(row, text);
    updateIntegrationButton(row, text);
    if (host.empty()) {
        row->status = ConsoleRow::Status::unavailable;
        updateConnectionButton(row, text);
        row->integrationMessage.Text(L"");
        return;
    }
    std::weak_ptr<ConsoleRow> weak = row;
    std::thread([weak, dispatcher, tools, text, host, revision] {
        ConsoleIntegrationResult result{1, {}};
        try {
            result = runConsoleIntegration(tools, host, L"status");
        } catch (const std::exception &error) {
            result.output = error.what();
        }
        dispatcher.TryEnqueue([weak, text, revision, result = std::move(result)] {
            auto row = weak.lock();
            if (!row || row->removed || row->revision != revision || row->busy)
                return;
            auto output = result.output;
            const auto end = output.find_last_not_of("\r\n ");
            if (end != std::string::npos)
                output.erase(end + 1);
            const auto line = output.find_last_of("\r\n");
            const auto status = line == std::string::npos ? output : output.substr(line + 1);
            if (result.exitCode == 0 && status == "enabled")
                row->status = ConsoleRow::Status::enabled;
            else if (result.exitCode == 0 && status == "disabled")
                row->status = ConsoleRow::Status::disabled;
            else if (result.exitCode == 0 && status == "stock-enabled")
                row->status = ConsoleRow::Status::stock_enabled;
            else if (result.exitCode == 0 && status == "stock-disabled")
                row->status = ConsoleRow::Status::stock_disabled;
            else
                row->status = ConsoleRow::Status::unavailable;
            updateConnectionButton(row, text);
            updateIntegrationButton(row, text);
            const char *message = row->status == ConsoleRow::Status::enabled
                                      ? "settings.integration_status_enabled"
                                  : row->status == ConsoleRow::Status::disabled
                                      ? "settings.integration_status_disabled"
                                  : row->status == ConsoleRow::Status::stock_enabled
                                      ? "settings.integration_status_stock_enabled"
                                  : row->status == ConsoleRow::Status::stock_disabled
                                      ? "settings.integration_status_stock_disabled"
                                      : "settings.integration_unavailable";
            row->integrationMessage.Text(text(message));
        });
    }).detach();
}

void changeIntegration(const std::shared_ptr<ConsoleRow> &row,
                       const Microsoft::UI::Dispatching::DispatcherQueue &dispatcher,
                       const ConsoleIntegrationTools &tools, const LocalizedText &text) {
    const auto action = row->status == ConsoleRow::Status::enabled ||
                                row->status == ConsoleRow::Status::stock_enabled
                            ? L"disable"
                            : L"enable";
    const auto previousStatus = row->status;
    // Keep the last verified state visible until the remote operation succeeds.
    updateIntegrationButton(row, text);
    const auto host = std::wstring(row->host.Text());
    row->busy = true;
    ++row->revision;
    row->timer.Stop();
    row->host.IsEnabled(false);
    row->remove.IsEnabled(false);
    row->integration.IsEnabled(false);
    row->integrationMessage.Text(L"");
    row->status = ConsoleRow::Status::checking;
    updateConnectionButton(row, text);
    std::weak_ptr<ConsoleRow> weak = row;
    std::thread([weak, dispatcher, tools, text, host, action, previousStatus] {
        ConsoleIntegrationResult result{1, {}};
        try {
            result = runConsoleIntegration(tools, host, action);
        } catch (const std::exception &error) {
            result.output = error.what();
        }
        dispatcher.TryEnqueue(
            [weak, dispatcher, tools, text, previousStatus, result = std::move(result)] {
                auto row = weak.lock();
                if (!row || row->removed)
                    return;
                row->busy = false;
                row->host.IsEnabled(true);
                row->remove.IsEnabled(true);
                if (result.exitCode == 0) {
                    checkIntegration(row, dispatcher, tools, text);
                    if (previousStatus == ConsoleRow::Status::enabled ||
                        previousStatus == ConsoleRow::Status::disabled) {
                        const auto message = text("settings.integration_restart_notice");
                        const auto title = text("ui.settings_2");
                        MessageBoxW(GetActiveWindow(), message.c_str(), title.c_str(),
                                    MB_OK | MB_ICONINFORMATION);
                    }
                    return;
                }
                row->status = previousStatus;
                updateConnectionButton(row, text);
                updateIntegrationButton(row, text);
                if (!result.output.empty()) {
                    try {
                        row->integrationMessage.Text(to_hstring(result.output));
                    } catch (const hresult_error &) {
                        row->integrationMessage.Text(text("settings.integration_unavailable"));
                    }
                } else if (result.exitCode != 0) {
                    row->integrationMessage.Text(text("settings.integration_unavailable"));
                }
            });
    }).detach();
}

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
                        const std::function<void()> &updateWorkspace, const LocalizedText &text,
                        const ConsoleIntegrationTools &consoleTools) {
    ContentDialog dialog;
    dialog.XamlRoot(window.Content().XamlRoot());
    dialog.HorizontalAlignment(HorizontalAlignment::Center);
    dialog.MaxWidth(680);
    dialog.Resources().Insert(box_value(L"ContentDialogMaxWidth"), box_value(680.0));
    const auto availableWidth = static_cast<double>(window.Content().XamlRoot().Size().Width);
    const auto contentWidth = std::max(0.0, std::min(600.0, availableWidth - 96.0));
    dialog.Title(box_value(text("ui.settings_2")));
    dialog.PrimaryButtonText(text("ui.save"));
    dialog.CloseButtonText(text("ui.cancel"));
    dialog.DefaultButton(ContentDialogButton::Primary);
    // Keep the dialog width independent of the focused TextBox's clear button
    // and the length of the paths displayed in each field.
    StackPanel content;
    content.Spacing(14);
    content.Width(std::min(480.0, contentWidth));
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
    // Reserve the same space for every tab, including the paths tab's 460px content area.
    tabs.Height(508);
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
    const auto dispatcher = window.DispatcherQueue();
    auto appendConsole = [consoles, rows, text, dispatcher,
                          consoleTools](const nlohmann::json &value) {
        auto row = std::make_shared<ConsoleRow>();
        StackPanel group;
        group.Spacing(4);
        row->name = TextBox();
        row->name.MinWidth(0);
        row->name.Header(box_value(text("settings.console_name")));
        row->name.Text(to_hstring(value.value("name", std::string())));
        row->host = TextBox();
        row->host.MinWidth(0);
        row->host.Header(box_value(text("settings.console_address")));
        row->host.PlaceholderText(hstring(text("settings.console_address_example").c_str()));
        row->host.Text(to_hstring(value.value("host", std::string())));
        row->model = ComboBox();
        row->model.MinWidth(0);
        row->model.Header(box_value(text("settings.console_model")));
        row->model.Items().Append(box_value(L"RG DS Plus"));
        row->model.Items().Append(box_value(L"RG DS"));
        row->model.SelectedIndex(value.value("model", std::string("rg-ds-plus")) == "rg-ds" ? 1
                                                                                            : 0);
        row->remove = Button();
        row->remove.Content(SymbolIcon(Symbol::Cancel));
        row->remove.Width(40);
        row->remove.Height(32);
        row->remove.Padding(Thickness{0, 0, 0, 0});
        row->remove.HorizontalContentAlignment(HorizontalAlignment::Center);
        row->remove.VerticalContentAlignment(VerticalAlignment::Center);
        row->remove.VerticalAlignment(VerticalAlignment::Bottom);
        ToolTipService::SetToolTip(row->remove, box_value(text("settings.remove_console")));
        Automation::AutomationProperties::SetName(row->remove,
                                                  hstring(text("settings.remove_console")));
        std::weak_ptr<ConsoleRow> weak = row;
        row->remove.Click([weak, group](auto &&, auto &&) {
            if (auto row = weak.lock()) {
                row->removed = true;
                row->timer.Stop();
            }
            group.Visibility(Visibility::Collapsed);
        });
        row->integration = Microsoft::UI::Xaml::Controls::Primitives::ToggleButton();
        row->integration.Content(SymbolIcon(Symbol::Switch));
        row->integration.Width(40);
        row->integration.Height(32);
        row->integration.Padding(Thickness{0, 0, 0, 0});
        row->integration.HorizontalContentAlignment(HorizontalAlignment::Center);
        row->integration.VerticalContentAlignment(VerticalAlignment::Center);
        row->integration.VerticalAlignment(VerticalAlignment::Bottom);
        row->connection = Button();
        row->connection.Width(40);
        row->connection.Height(32);
        row->connection.Padding(Thickness{0, 0, 0, 0});
        row->connection.HorizontalContentAlignment(HorizontalAlignment::Center);
        row->connection.VerticalContentAlignment(VerticalAlignment::Center);
        row->connection.VerticalAlignment(VerticalAlignment::Bottom);
        row->connection.Click([weak, dispatcher, consoleTools, text](auto &&, auto &&) {
            if (auto row = weak.lock(); row && !row->removed && !row->busy)
                checkIntegration(row, dispatcher, consoleTools, text);
        });
        row->integrationMessage = TextBlock();
        row->integrationMessage.TextWrapping(TextWrapping::Wrap);
        row->timer = dispatcher.CreateTimer();
        row->timer.IsRepeating(false);
        row->timer.Interval(std::chrono::milliseconds(350));
        row->timer.Tick([weak, dispatcher, consoleTools, text](auto &&, auto &&) {
            if (auto row = weak.lock(); row && !row->removed && !row->busy)
                checkIntegration(row, dispatcher, consoleTools, text);
        });
        row->host.TextChanged([weak, text](auto &&, auto &&) {
            if (auto row = weak.lock(); row && !row->busy) {
                ++row->revision;
                row->timer.Stop();
                row->status = ConsoleRow::Status::checking;
                updateConnectionButton(row, text);
                updateIntegrationButton(row, text);
                row->integrationMessage.Text(L"");
                row->timer.Start();
            }
        });
        row->integration.Click([weak, dispatcher, consoleTools, text](auto &&, auto &&) {
            if (auto row = weak.lock(); row && !row->busy) {
                if (row->status != ConsoleRow::Status::checking &&
                    row->status != ConsoleRow::Status::unavailable)
                    changeIntegration(row, dispatcher, consoleTools, text);
            }
        });
        Grid fieldsRow;
        fieldsRow.ColumnSpacing(8);
        ColumnDefinition connectionColumn;
        connectionColumn.Width(GridLengthHelper::Auto());
        fieldsRow.ColumnDefinitions().Append(connectionColumn);
        for (double width : {0.8, 1.1, 1.6}) {
            ColumnDefinition column;
            column.Width(GridLengthHelper::FromValueAndType(width, GridUnitType::Star));
            fieldsRow.ColumnDefinitions().Append(column);
        }
        for (int i = 0; i < 2; ++i) {
            ColumnDefinition buttonColumn;
            buttonColumn.Width(GridLengthHelper::Auto());
            fieldsRow.ColumnDefinitions().Append(buttonColumn);
        }
        row->model.HorizontalAlignment(HorizontalAlignment::Stretch);
        Grid::SetColumn(row->name, 1);
        Grid::SetColumn(row->model, 2);
        Grid::SetColumn(row->host, 3);
        Grid::SetColumn(row->integration, 4);
        Grid::SetColumn(row->remove, 5);
        fieldsRow.Children().Append(row->connection);
        fieldsRow.Children().Append(row->name);
        fieldsRow.Children().Append(row->model);
        fieldsRow.Children().Append(row->host);
        fieldsRow.Children().Append(row->integration);
        fieldsRow.Children().Append(row->remove);
        group.Children().Append(fieldsRow);
        group.Children().Append(row->integrationMessage);
        consoles.Children().Append(group);
        rows->push_back(row);
        checkIntegration(row, dispatcher, consoleTools, text);
    };
    for (const auto &console : initial.at("consoles"))
        appendConsole(console);
    Button add;
    add.Content(box_value(text("settings.add_console")));
    add.Click(
        [appendConsole](auto &&, auto &&) { appendConsole(nlohmann::json{{"model", "rg-ds"}}); });
    ScrollViewer consoleScroller;
    consoleScroller.Content(consoles);
    Grid consoleContent;
    consoleContent.Height(460);
    consoleContent.RowSpacing(10);
    RowDefinition listRow;
    listRow.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    consoleContent.RowDefinitions().Append(listRow);
    RowDefinition addRow;
    addRow.Height(GridLengthHelper::Auto());
    consoleContent.RowDefinitions().Append(addRow);
    Grid::SetRow(add, 1);
    consoleContent.Children().Append(consoleScroller);
    consoleContent.Children().Append(add);
    TabViewItem consolesTab;
    consolesTab.Header(box_value(text("settings.consoles")));
    consolesTab.IsClosable(false);
    consolesTab.Content(consoleContent);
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
    ScrollViewer advancedScroller;
    advancedScroller.MaxHeight(460);
    advancedScroller.Content(advancedPanel);
    advancedTab.Content(advancedScroller);
    tabs.TabItems().Append(advancedTab);
    tabs.SelectedIndex(0);
    StackPanel dialogContent;
    dialogContent.Width(contentWidth);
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
                if (!selectedFound)
                    values["console_host"] = values["consoles"].empty()
                                                 ? nlohmann::json("")
                                                 : values["consoles"][0].at("host");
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
