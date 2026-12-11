#include "workshop_inspector.hpp"
#include "../../../../src/workshop/editor/layout_items.hpp"
#include <cmath>
#include <algorithm>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace companion::workshop::editor;

namespace retro_canvas::windows::workshop {
InspectorView
makeInspector(const LocalizedText &text, const std::function<void(int, int)> &changePosition,
              const std::function<std::optional<std::string>(const std::string &)> &changeText,
              const std::function<void()> &remove,
              const std::function<void(const std::string &)> &changeImage) {
    InspectorView view;
    view.updating = std::make_shared<bool>(false);
    view.panel = StackPanel();
    view.panel.Spacing(8);
    view.panel.MinHeight(360);
    view.title = TextBlock();
    view.title.FontSize(16);
    view.title.TextWrapping(TextWrapping::Wrap);
    view.panel.Children().Append(view.title);
    view.details = TextBlock();
    view.details.TextWrapping(TextWrapping::Wrap);
    view.panel.Children().Append(view.details);
    view.textValue = TextBox();
    view.textValue.Header(box_value(text("workshop.text")));
    view.panel.Children().Append(view.textValue);
    view.textHelp = TextBlock();
    view.textHelp.Text(text("workshop.text_help"));
    view.textHelp.FontSize(12);
    view.textHelp.TextWrapping(TextWrapping::Wrap);
    view.panel.Children().Append(view.textHelp);
    view.imageValue = ComboBox();
    view.imageValue.Header(box_value(text("workshop.image")));
    view.imageValue.HorizontalAlignment(HorizontalAlignment::Stretch);
    view.panel.Children().Append(view.imageValue);
    auto updatingImage = view.updating;
    view.imageValue.SelectionChanged(
        [updatingImage, changeImage](auto const &sender, auto const &) {
            if (*updatingImage)
                return;
            if (auto item = sender.template as<ComboBox>().SelectedItem().try_as<ComboBoxItem>())
                if (item.IsEnabled())
                    changeImage(to_string(unbox_value<hstring>(item.Tag())));
        });
    view.position = StackPanel();
    view.position.Spacing(8);
    TextBlock heading;
    heading.Text(text("workshop.position"));
    view.position.Children().Append(heading);
    auto makeBox = [&](const char *key, int maximum) {
        NumberBox box;
        box.Minimum(0);
        box.Maximum(maximum);
        Automation::AutomationProperties::SetName(box, text(key));
        box.SmallChange(1);
        box.LargeChange(10);
        box.SpinButtonPlacementMode(NumberBoxSpinButtonPlacementMode::Inline);
        box.ValidationMode(NumberBoxValidationMode::InvalidInputOverwritten);
        return box;
    };
    view.x = makeBox("workshop.x", 319);
    view.y = makeBox("workshop.y", 239);
    auto addCoordinate = [&](const char *key, const NumberBox &box) {
        Grid row;
        row.ColumnSpacing(8);
        ColumnDefinition labelColumn, fieldColumn;
        labelColumn.Width(GridLengthHelper::Auto());
        fieldColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        row.ColumnDefinitions().Append(labelColumn);
        row.ColumnDefinitions().Append(fieldColumn);
        TextBlock label;
        label.Text(text(key));
        label.MinWidth(16);
        label.VerticalAlignment(VerticalAlignment::Center);
        row.Children().Append(label);
        Grid::SetColumn(box, 1);
        row.Children().Append(box);
        view.position.Children().Append(row);
    };
    addCoordinate("workshop.x", view.x);
    addCoordinate("workshop.y", view.y);
    view.alignment = TextBlock();
    view.alignment.Text(text("workshop.aligned_help"));
    view.alignment.FontSize(12);
    view.alignment.TextWrapping(TextWrapping::Wrap);
    view.position.Children().Append(view.alignment);
    view.panel.Children().Append(view.position);
    view.remove = Button();
    view.remove.Content(box_value(text("workshop.remove")));
    view.remove.Click([remove](auto &&, auto &&) { remove(); });
    view.panel.Children().Append(view.remove);
    auto weakX = make_weak(view.x), weakY = make_weak(view.y);
    auto updating = view.updating;
    auto changed = [weakX, weakY, updating, changePosition](auto &&, auto &&) {
        if (*updating)
            return;
        auto x = weakX.get(), y = weakY.get();
        if (x && y && std::isfinite(x.Value()) && std::isfinite(y.Value())) {
            const int px = static_cast<int>(std::round(x.Value())),
                      py = static_cast<int>(std::round(y.Value()));
            *updating = true;
            x.Value(px);
            y.Value(py);
            *updating = false;
            changePosition(px, py);
        }
    };
    view.x.ValueChanged(changed);
    view.y.ValueChanged(changed);
    view.textValue.TextChanged([updating, changeText](auto const &sender, auto const &) {
        if (*updating)
            return;
        auto box = sender.template as<TextBox>();
        const auto actual = changeText(to_string(box.Text()));
        if (!actual)
            return;
        auto sanitized = to_hstring(*actual);
        if (box.Text() != sanitized) {
            const auto position = box.SelectionStart();
            *updating = true;
            box.Text(sanitized);
            box.SelectionStart(std::min(position, static_cast<int32_t>(sanitized.size())));
            *updating = false;
        }
    });
    return view;
}

void updateInspector(const InspectorView &view, const EditorState &state,
                     const LocalizedText &text) {
    *view.updating = true;
    const auto index = static_cast<size_t>(state.tab);
    const auto selected = state.selections[index];
    if (selected && state.document) {
        for (const auto &item : layout_items(*state.document, state.tab)) {
            if (item.source.index == selected->index &&
                item.source.container == selected->container) {
                auto title = state.tab == ItemList::components ? compact_component_name(item.name)
                                                               : item.name;
                view.title.Text(to_hstring(title));
                view.details.Visibility(Visibility::Collapsed);
                const bool isText = state.tab == ItemList::texts;
                const bool isImage = state.tab == ItemList::images;
                view.textValue.Text(isText ? to_hstring(item.value) : hstring{});
                view.textValue.Visibility(isText ? Visibility::Visible : Visibility::Collapsed);
                view.textHelp.Visibility(isText ? Visibility::Visible : Visibility::Collapsed);
                view.imageValue.Visibility(isImage ? Visibility::Visible : Visibility::Collapsed);
                if (isImage) {
                    const auto current = item.value + ".png";
                    view.imageValue.Items().Clear();
                    auto addChoice = [&](const std::string &name, bool enabled) {
                        ComboBoxItem choice;
                        choice.Content(
                            box_value(to_hstring(name.substr(name.find_last_of('/') + 1))));
                        choice.Tag(box_value(to_hstring(name)));
                        choice.IsEnabled(enabled);
                        view.imageValue.Items().Append(choice);
                        if (name == current)
                            view.imageValue.SelectedIndex(
                                static_cast<int32_t>(view.imageValue.Items().Size() - 1));
                    };
                    if (std::find(state.image_catalog.begin(), state.image_catalog.end(),
                                  current) == state.image_catalog.end())
                        addChoice(current, false);
                    for (const auto &name : state.image_catalog)
                        addChoice(name, true);
                }
                view.x.Value(item.x);
                view.y.Value(item.y);
                view.x.IsEnabled(item.edits_x);
                view.y.IsEnabled(item.edits_y);
                view.alignment.Visibility(!item.edits_x || !item.edits_y ? Visibility::Visible
                                                                         : Visibility::Collapsed);
                view.position.Visibility(Visibility::Visible);
                view.remove.Visibility(Visibility::Visible);
                *view.updating = false;
                return;
            }
        }
    }
    view.title.Text(text("workshop.nothing_selected"));
    view.details.Visibility(Visibility::Collapsed);
    view.textValue.Visibility(Visibility::Collapsed);
    view.textHelp.Visibility(Visibility::Collapsed);
    view.imageValue.Visibility(Visibility::Collapsed);
    view.position.Visibility(Visibility::Collapsed);
    view.remove.Visibility(Visibility::Collapsed);
    *view.updating = false;
}
} // namespace retro_canvas::windows::workshop
