#include "workshop_editor_view.hpp"
#include "workshop_canvas_panel.hpp"
#include "workshop_inspector.hpp"
#include "../../../../src/workshop/editor/layout_items.hpp"
#include <algorithm>
#include <memory>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace retro_canvas::windows::workshop {
EditorView makeEditorView(
    const EditorState &state, const LocalizedText &text, const std::function<void()> &close,
    const std::function<void()> &openCanvas, const std::function<void()> &save,
    const std::function<void(companion::workshop::editor::ItemList)> &changeTab,
    const SelectLayoutItem &selectItem,
    const std::function<std::optional<std::string>(companion::workshop::editor::ItemSource, int,
                                                   int)> &changePosition,
    const std::function<std::optional<std::string>(companion::workshop::editor::ItemSource,
                                                   const std::string &)> &changeText,
    const std::function<void(const std::string &)> &addComponent,
    const std::function<void(companion::workshop::editor::ItemSource)> &removeItem,
    const std::function<void(companion::workshop::editor::ItemSource, std::size_t)> &moveItem,
    const std::function<void(const std::string &)> &addText,
    const std::function<void(const std::string &)> &addImage,
    const std::function<void()> &refreshImages,
    const std::function<std::optional<std::string>(companion::workshop::editor::ItemSource,
                                                   const std::string &)> &changeImage) {
    auto frame =
        Markup::XamlReader::Load(
            LR"(<Border xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" Background="{ThemeResource CardBackgroundFillColorDefaultBrush}" BorderBrush="{ThemeResource CardStrokeColorDefaultBrush}" BorderThickness="1" CornerRadius="8" />)")
            .as<Border>();
    StackPanel content;
    content.Padding(Thickness{20, 20, 20, 20});
    content.Spacing(12);
    StackPanel actions;
    actions.Orientation(Orientation::Horizontal);
    actions.Spacing(8);
    Button openButton;
    openButton.Content(box_value(text("workshop.run_sample_data")));
    openButton.Click([openCanvas](auto &&, auto &&) { openCanvas(); });
    actions.Children().Append(openButton);
    Button saveButton;
    saveButton.Content(box_value(text("ui.save")));
    saveButton.IsEnabled(false);
    saveButton.Click([save](auto &&, auto &&) { save(); });
    actions.Children().Append(saveButton);
    Button closeButton;
    closeButton.Content(box_value(text("ui.close")));
    closeButton.Style(
        Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
    closeButton.Click([close](auto &&, auto &&) { close(); });
    actions.Children().Append(closeButton);
    actions.HorizontalAlignment(HorizontalAlignment::Right);
    TextBlock notice;
    notice.TextWrapping(TextWrapping::Wrap);
    notice.FontSize(12);
    content.Children().Append(notice);

    auto current = std::make_shared<EditorState>(state);
    auto inspector = makeInspector(
        text,
        [current, changePosition](int x, int y) {
            const auto selected = current->selections[static_cast<size_t>(current->tab)];
            if (!selected)
                return;
            auto changed = changePosition(*selected, x, y);
            if (changed)
                current->document =
                    companion::workshop::editor::LayoutDocument::parse(std::move(*changed));
        },
        [current, changeText](const std::string &value) -> std::optional<std::string> {
            const auto selected = current->selections[static_cast<size_t>(current->tab)];
            if (!selected || current->tab != companion::workshop::editor::ItemList::texts)
                return {};
            auto changed = changeText(*selected, value);
            if (changed)
                current->document =
                    companion::workshop::editor::LayoutDocument::parse(std::move(*changed));
            if (current->document)
                for (const auto &item :
                     companion::workshop::editor::layout_items(*current->document, current->tab))
                    if (item.source.index == selected->index &&
                        item.source.container == selected->container)
                        return item.value;
            return {};
        },
        [current, removeItem] {
            const auto selected = current->selections[static_cast<size_t>(current->tab)];
            if (selected)
                removeItem(*selected);
        },
        [current, changeImage](const std::string &name) {
            const auto selected = current->selections[static_cast<size_t>(current->tab)];
            if (!selected || current->tab != companion::workshop::editor::ItemList::images)
                return;
            auto changed = changeImage(*selected, name);
            if (changed)
                current->document =
                    companion::workshop::editor::LayoutDocument::parse(std::move(*changed));
        });
    updateInspector(inspector, *current, text);
    auto list = makeLayoutList(
        state, text,
        [current, inspector, text, changeTab](auto tab) {
            current->tab = tab;
            changeTab(tab);
            updateInspector(inspector, *current, text);
        },
        [current, inspector, text, selectItem](auto listKind, auto selection) {
            current->selections[static_cast<size_t>(listKind)] = selection;
            selectItem(listKind, selection);
            updateInspector(inspector, *current, text);
        },
        addComponent, moveItem, addText, addImage, refreshImages);
    list.panel.MinHeight(360);
    auto canvas = makeCanvasPanel(text);
    Grid columns;
    columns.ColumnSpacing(16);
    columns.Width(802);
    ColumnDefinition listColumn, canvasColumn, inspectorColumn;
    listColumn.Width(GridLengthHelper::FromValueAndType(230, GridUnitType::Pixel));
    canvasColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    canvasColumn.MinWidth(320);
    inspectorColumn.Width(GridLengthHelper::FromValueAndType(220, GridUnitType::Pixel));
    columns.ColumnDefinitions().Append(listColumn);
    columns.ColumnDefinitions().Append(canvasColumn);
    columns.ColumnDefinitions().Append(inspectorColumn);
    columns.Children().Append(list.panel);
    Grid::SetColumn(canvas.panel, 1);
    columns.Children().Append(canvas.panel);
    Grid::SetColumn(inspector.panel, 2);
    columns.Children().Append(inspector.panel);
    ScrollViewer scroll;
    scroll.HorizontalScrollMode(ScrollMode::Auto);
    scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Auto);
    scroll.VerticalScrollMode(ScrollMode::Disabled);
    scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Disabled);
    scroll.Content(columns);
    auto weakColumns = make_weak(columns);
    scroll.SizeChanged([weakColumns](auto &&, SizeChangedEventArgs const &args) {
        if (auto grid = weakColumns.get())
            grid.Width(std::max(802.0, static_cast<double>(args.NewSize().Width)));
    });
    content.Children().Append(scroll);
    frame.Child(content);
    return {frame,         actions,    canvas.preview, canvas.selection,
            canvas.status, saveButton, notice,         list};
}
} // namespace retro_canvas::windows::workshop
