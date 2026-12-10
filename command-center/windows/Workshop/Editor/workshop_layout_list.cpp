#include "workshop_layout_list.hpp"
#include "../../../../src/workshop/editor/layout_items.hpp"
#include <algorithm>
#include <memory>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.System.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace companion::workshop::editor;

namespace retro_canvas::windows::workshop {
void updateComponentPicker(const LayoutListView &view, const EditorState &state) {
    if (!view.picker || !view.add)
        return;
    view.picker.Items().Clear();
    view.add.IsEnabled(false);
    const auto entries = state.document ? layout_items(*state.document, ItemList::components)
                                        : std::vector<LayoutItem>{};
    for (const auto &name : state.component_catalog) {
        ComboBoxItem item;
        item.Content(box_value(to_hstring(compact_component_name(name))));
        item.Tag(box_value(to_hstring(name)));
        item.IsEnabled(std::none_of(entries.begin(), entries.end(),
                                    [&](const auto &entry) { return entry.value == name; }));
        view.picker.Items().Append(item);
    }
    view.picker.IsEnabled(!state.component_catalog.empty());
}

LayoutListView makeLayoutList(const EditorState &state, const LocalizedText &text,
                              const std::function<void(ItemList)> &changeTab,
                              const SelectLayoutItem &selectItem,
                              const std::function<void(const std::string &)> &addComponent,
                              const std::function<void(ItemSource, std::size_t)> &moveItem,
                              const std::function<void(const std::string &)> &addText,
                              const std::function<void(const std::string &)> &addImage,
                              const std::function<void()> &refreshImages) {
    StackPanel panel;
    panel.Spacing(6);
    TextBlock heading;
    heading.Text(text("workshop.in_this_layout"));
    heading.FontSize(18);
    panel.Children().Append(heading);
    Pivot tabs;
    const ItemList kinds[] = {ItemList::components, ItemList::texts, ItemList::images};
    const char *keys[] = {"workshop.tab.components", "workshop.tab.texts", "workshop.tab.images"};
    for (int n = 0; n < 3; ++n) {
        auto kind = kinds[n];
        auto entries =
            state.document ? layout_items(*state.document, kind) : std::vector<LayoutItem>{};
        PivotItem tab;
        TextBlock tabLabel;
        tabLabel.Text(text(keys[n]));
        tabLabel.FontSize(14);
        tab.Header(tabLabel);
        {
            auto list =
                Markup::XamlReader::Load(
                    LR"(<ListView xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" BorderBrush="{ThemeResource ControlStrongStrokeColorDefaultBrush}" BorderThickness="1" />)")
                    .as<ListView>();
            list.SelectionMode(ListViewSelectionMode::Single);
            list.MinHeight(200);
            list.MaxHeight(300);
            list.CanDragItems(true);
            list.CanReorderItems(true);
            list.AllowDrop(true);
            auto items = single_threaded_observable_vector<Windows::Foundation::IInspectable>();
            for (const auto &entry : entries) {
                auto title =
                    kind == ItemList::components ? compact_component_name(entry.name) : entry.name;
                hstring itemTitle = title.empty() ? hstring(L" ") : to_hstring(title);
                items.Append(box_value(itemTitle));
            }
            list.ItemsSource(items);
            const auto &selected = state.selections[n];
            if (selected)
                for (size_t i = 0; i < entries.size(); ++i)
                    if (entries[i].source.index == selected->index &&
                        entries[i].source.container == selected->container) {
                        list.SelectedIndex(static_cast<int>(i));
                        break;
                    }

            struct DragState {
                bool active = false;
                bool dropped = false;
                uint32_t original = 0;
                Windows::Foundation::IInspectable item{nullptr};
            };

            auto drag = std::make_shared<DragState>();
            list.SelectionChanged(
                [entries, kind, selectItem, drag](auto const &sender, auto const &) {
                    if (drag->active)
                        return;
                    int selectedIndex = sender.template as<ListView>().SelectedIndex();
                    if (selectedIndex >= 0 && static_cast<size_t>(selectedIndex) < entries.size())
                        selectItem(kind, entries[selectedIndex].source);
                    else
                        selectItem(kind, std::nullopt);
                });
            list.DragItemsStarting([drag](auto const &sender,
                                          DragItemsStartingEventArgs const &args) {
                uint32_t index = 0;
                if (args.Items().Size() != 1 ||
                    !sender.template as<ListView>().Items().IndexOf(args.Items().GetAt(0), index)) {
                    args.Cancel(true);
                    return;
                }
                drag->active = true;
                drag->dropped = false;
                drag->original = index;
                drag->item = args.Items().GetAt(0);
                args.Data().Properties().Insert(L"RetroCanvasWorkshopItem", box_value(index));
                args.Data().RequestedOperation(
                    Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });
            list.DragOver([drag](auto const &, DragEventArgs const &args) {
                if (drag->active)
                    args.AcceptedOperation(
                        Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
            });
            list.Drop([drag, entries, moveItem](auto const &sender, DragEventArgs const &args) {
                if (!drag->active || drag->original >= entries.size())
                    return;
                auto target = sender.template as<ListView>();
                // Compute an insertion slot using realized containers, like the
                // Gallery sample, while preserving the original item identity.
                std::optional<std::size_t> slot;
                for (uint32_t i = 0; i < target.Items().Size(); ++i) {
                    auto row =
                        target.ContainerFromIndex(static_cast<int32_t>(i)).try_as<ListViewItem>();
                    if (!row)
                        continue;
                    const auto y = args.GetPosition(row).Y;
                    if (y < row.ActualHeight() / 2.0) {
                        slot = i;
                        break;
                    }
                    slot = static_cast<std::size_t>(i) + 1;
                }
                if (!slot)
                    return;
                auto destination = *slot;
                if (destination > drag->original)
                    --destination;
                drag->dropped = true;
                args.AcceptedOperation(
                    Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
                args.Handled(true);
                if (destination < entries.size() && destination != drag->original)
                    moveItem(entries[drag->original].source, destination);
            });
            list.DragItemsCompleted(
                [drag, entries, moveItem](auto const &sender, DragItemsCompletedEventArgs const &) {
                    if (!drag->active)
                        return;
                    uint32_t destination = 0;
                    const bool found =
                        sender.template as<ListView>().Items().IndexOf(drag->item, destination);
                    drag->active = false;
                    drag->item = nullptr;
                    if (!drag->dropped && found && drag->original < entries.size() &&
                        destination < entries.size() && destination != drag->original)
                        moveItem(entries[drag->original].source, destination);
                });
            Grid listArea;
            listArea.Children().Append(list);
            if (entries.empty()) {
                TextBlock empty;
                empty.Text(text("workshop.empty_list"));
                empty.Margin(Thickness{12, 12, 12, 12});
                empty.IsHitTestVisible(false);
                listArea.Children().Append(empty);
            }
            tab.Content(listArea);
        }
        tabs.Items().Append(tab);
    }
    tabs.SelectedIndex(static_cast<int>(state.tab));
    tabs.SelectionChanged([changeTab](auto const &sender, auto const &) {
        int index = sender.template as<Pivot>().SelectedIndex();
        if (index >= 0 && index < 3)
            changeTab(static_cast<ItemList>(index));
    });
    panel.Children().Append(tabs);
    Grid controls;
    controls.ColumnSpacing(8);
    ColumnDefinition pickerColumn, buttonColumn;
    pickerColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    buttonColumn.Width(GridLengthHelper::Auto());
    controls.ColumnDefinitions().Append(pickerColumn);
    controls.ColumnDefinitions().Append(buttonColumn);
    ComboBox picker;
    picker.PlaceholderText(text("ui.components"));
    picker.HorizontalAlignment(HorizontalAlignment::Stretch);
    Automation::AutomationProperties::SetName(picker, text("workshop.add_component"));
    controls.Children().Append(picker);
    Button add;
    add.Content(box_value(L"+"));
    add.IsEnabled(false);
    Automation::AutomationProperties::SetName(add, text("workshop.add_component"));
    Grid::SetColumn(add, 1);
    controls.Children().Append(add);
    controls.Visibility(state.tab == ItemList::components ? Visibility::Visible
                                                          : Visibility::Collapsed);
    auto weakControls = make_weak(controls);
    tabs.SelectionChanged([weakControls](auto const &sender, auto const &) {
        if (auto value = weakControls.get())
            value.Visibility(sender.template as<Pivot>().SelectedIndex() == 0
                                 ? Visibility::Visible
                                 : Visibility::Collapsed);
    });
    auto weakAdd = make_weak(add);
    auto weakPicker = make_weak(picker);
    picker.SelectionChanged([weakAdd](auto const &sender, auto const &) {
        if (auto value = weakAdd.get()) {
            auto item = sender.template as<ComboBox>().SelectedItem().try_as<ComboBoxItem>();
            value.IsEnabled(item && item.IsEnabled());
        }
    });
    add.Click([weakPicker, addComponent](auto &&, auto &&) {
        if (auto value = weakPicker.get())
            if (auto item = value.SelectedItem().try_as<ComboBoxItem>(); item && item.IsEnabled())
                addComponent(to_string(unbox_value<hstring>(item.Tag())));
    });
    panel.Children().Append(controls);
    Grid textControls;
    textControls.ColumnSpacing(8);
    ColumnDefinition textColumn, textButtonColumn;
    textColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    textButtonColumn.Width(GridLengthHelper::Auto());
    textControls.ColumnDefinitions().Append(textColumn);
    textControls.ColumnDefinitions().Append(textButtonColumn);
    TextBox newText;
    newText.PlaceholderText(text("workshop.new_text_placeholder"));
    newText.Text(to_hstring(*state.new_text));
    textControls.Children().Append(newText);
    Button textAdd;
    textAdd.Content(box_value(text("workshop.add")));
    textAdd.IsEnabled(!newText.Text().empty());
    Grid::SetColumn(textAdd, 1);
    textControls.Children().Append(textAdd);
    auto weakText = make_weak(newText);
    auto weakTextAdd = make_weak(textAdd);
    newText.TextChanged(
        [weakTextAdd, draftText = state.new_text](auto const &sender, auto const &) {
            *draftText = to_string(sender.template as<TextBox>().Text());
            if (auto button = weakTextAdd.get())
                button.IsEnabled(!sender.template as<TextBox>().Text().empty());
        });
    auto submitText = [weakText, addText] {
        if (auto box = weakText.get(); box && !box.Text().empty())
            addText(to_string(box.Text()));
    };
    textAdd.Click([submitText](auto &&, auto &&) { submitText(); });
    newText.KeyDown([submitText](auto &&, auto const &args) {
        if (args.Key() == Windows::System::VirtualKey::Enter) {
            args.Handled(true);
            submitText();
        }
    });
    textControls.Visibility(state.tab == ItemList::texts ? Visibility::Visible
                                                         : Visibility::Collapsed);
    panel.Children().Append(textControls);
    StackPanel imageControls;
    imageControls.Spacing(6);
    Grid imageRow;
    imageRow.ColumnSpacing(8);
    ColumnDefinition imageColumn, imageAddColumn, refreshColumn;
    imageColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    imageAddColumn.Width(GridLengthHelper::Auto());
    refreshColumn.Width(GridLengthHelper::Auto());
    imageRow.ColumnDefinitions().Append(imageColumn);
    imageRow.ColumnDefinitions().Append(imageAddColumn);
    imageRow.ColumnDefinitions().Append(refreshColumn);
    ComboBox imagePicker;
    imagePicker.PlaceholderText(text("workshop.choose_image"));
    imagePicker.HorizontalAlignment(HorizontalAlignment::Stretch);
    for (const auto &name : state.image_catalog) {
        ComboBoxItem item;
        item.Content(box_value(to_hstring(name.substr(name.find_last_of('/') + 1))));
        item.Tag(box_value(to_hstring(name)));
        imagePicker.Items().Append(item);
    }
    imagePicker.IsEnabled(!state.image_catalog.empty());
    imageRow.Children().Append(imagePicker);
    Button imageAdd;
    imageAdd.Content(box_value(text("workshop.add")));
    imageAdd.IsEnabled(false);
    Grid::SetColumn(imageAdd, 1);
    imageRow.Children().Append(imageAdd);
    Button refresh;
    SymbolIcon refreshIcon;
    refreshIcon.Symbol(Symbol::Refresh);
    refresh.Content(refreshIcon);
    Automation::AutomationProperties::SetName(refresh, text("workshop.refresh_images"));
    refresh.Click([refreshImages](auto &&, auto &&) { refreshImages(); });
    Grid::SetColumn(refresh, 2);
    imageRow.Children().Append(refresh);
    auto weakImageAdd = make_weak(imageAdd);
    auto weakImagePicker = make_weak(imagePicker);
    imagePicker.SelectionChanged([weakImageAdd](auto const &sender, auto const &) {
        if (auto b = weakImageAdd.get())
            b.IsEnabled(sender.template as<ComboBox>().SelectedIndex() >= 0);
    });
    imageAdd.Click([weakImagePicker, addImage](auto &&, auto &&) {
        if (auto p = weakImagePicker.get())
            if (auto item = p.SelectedItem().try_as<ComboBoxItem>())
                addImage(to_string(unbox_value<hstring>(item.Tag())));
    });
    imageControls.Children().Append(imageRow);
    if (!state.image_catalog_error.empty() || state.image_catalog.empty()) {
        TextBlock message;
        message.Text(state.image_catalog_error.empty() ? text("workshop.no_decorations")
                                                       : state.image_catalog_error);
        message.TextWrapping(TextWrapping::Wrap);
        message.FontSize(12);
        imageControls.Children().Append(message);
    }
    imageControls.Visibility(state.tab == ItemList::images ? Visibility::Visible
                                                           : Visibility::Collapsed);
    panel.Children().Append(imageControls);
    auto weakTextControls = make_weak(textControls);
    auto weakImageControls = make_weak(imageControls);
    tabs.SelectionChanged([weakTextControls, weakImageControls](auto const &sender, auto const &) {
        const auto index = sender.template as<Pivot>().SelectedIndex();
        if (auto value = weakTextControls.get())
            value.Visibility(index == 1 ? Visibility::Visible : Visibility::Collapsed);
        if (auto value = weakImageControls.get())
            value.Visibility(index == 2 ? Visibility::Visible : Visibility::Collapsed);
    });
    LayoutListView view{panel, picker, add};
    updateComponentPicker(view, state);
    return view;
}
} // namespace retro_canvas::windows::workshop
