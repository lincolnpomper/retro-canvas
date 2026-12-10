#include "workshop_canvas_panel.hpp"
#include "../Preview/workshop_preview_scale.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Hosting.h>
#include <winrt/Microsoft.UI.Composition.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace retro_canvas::windows::workshop {
CanvasPanel makeCanvasPanel(const LocalizedText &text) {
    StackPanel panel;
    panel.Spacing(10);
    Grid heading;
    heading.ColumnSpacing(8);
    ColumnDefinition titleColumn, scaleColumn, stateColumn;
    titleColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    scaleColumn.Width(GridLengthHelper::Auto());
    stateColumn.Width(GridLengthHelper::Auto());
    heading.ColumnDefinitions().Append(titleColumn);
    heading.ColumnDefinitions().Append(scaleColumn);
    heading.ColumnDefinitions().Append(stateColumn);
    TextBlock title;
    title.Text(text("workshop.canvas_preview"));
    title.FontSize(16);
    heading.Children().Append(title);
    TextBlock scaleLabel;
    scaleLabel.Text(L"1×");
    scaleLabel.FontSize(12);
    scaleLabel.VerticalAlignment(VerticalAlignment::Center);
    Grid::SetColumn(scaleLabel, 1);
    heading.Children().Append(scaleLabel);
    TextBlock simulated;
    simulated.Text(text("workshop.simulated_data"));
    simulated.FontSize(12);
    simulated.VerticalAlignment(VerticalAlignment::Center);
    Grid::SetColumn(simulated, 2);
    heading.Children().Append(simulated);
    panel.Children().Append(heading);
    auto background =
        Markup::XamlReader::Load(
            LR"(<Border xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" Background="{ThemeResource SubtleFillColorSecondaryBrush}" CornerRadius="6" />)")
            .as<Border>();
    background.MinHeight(240);
    background.HorizontalAlignment(HorizontalAlignment::Stretch);
    Grid previewArea;
    previewArea.Width(320);
    previewArea.Height(240);
    previewArea.HorizontalAlignment(HorizontalAlignment::Center);
    Grid preview;
    previewArea.Children().Append(preview);
    preview.SizeChanged([](auto const &sender, SizeChangedEventArgs const &args) {
        auto target = sender.template as<Grid>();
        auto child = Hosting::ElementCompositionPreview::GetElementChildVisual(target);
        if (child)
            if (auto visual = child.try_as<Microsoft::UI::Composition::SpriteVisual>())
                visual.Size({args.NewSize().Width, args.NewSize().Height});
    });
    Canvas overlay;
    overlay.Width(320);
    overlay.Height(240);
    overlay.HorizontalAlignment(HorizontalAlignment::Left);
    overlay.VerticalAlignment(VerticalAlignment::Top);
    overlay.IsHitTestVisible(false);
    Media::ScaleTransform overlayScale;
    overlay.RenderTransform(overlayScale);
    auto selection =
        Markup::XamlReader::Load(
            LR"(<Border xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" BorderBrush="{ThemeResource AccentFillColorDefaultBrush}" BorderThickness="2" />)")
            .as<Border>();
    selection.Visibility(Visibility::Collapsed);
    overlay.Children().Append(selection);
    previewArea.Children().Append(overlay);
    background.Child(previewArea);
    auto resizePreview = [previewArea, overlayScale, scaleLabel](double width) {
        const int scale = previewScale(width);
        if (previewArea.Width() != 320.0 * scale) {
            previewArea.Width(320.0 * scale);
            previewArea.Height(240.0 * scale);
            overlayScale.ScaleX(scale);
            overlayScale.ScaleY(scale);
        }
        scaleLabel.Text(std::to_wstring(scale) + L"×");
    };
    background.SizeChanged([resizePreview](auto &&, SizeChangedEventArgs const &args) {
        resizePreview(args.NewSize().Width);
    });
    background.Loaded([resizePreview](auto const &sender, auto const &) {
        resizePreview(sender.template as<Border>().ActualWidth());
    });
    panel.Children().Append(background);
    TextBlock status;
    status.Visibility(Visibility::Collapsed);
    status.TextWrapping(TextWrapping::Wrap);
    status.FontSize(12);
    panel.Children().Append(status);
    return {panel, preview, selection, status};
}

void showCanvasPreview(const Grid &target, const Media::LoadedImageSurface &surface) {
    auto compositor = Hosting::ElementCompositionPreview::GetElementVisual(target).Compositor();
    auto brush = compositor.CreateSurfaceBrush(surface);
    brush.BitmapInterpolationMode(
        Microsoft::UI::Composition::CompositionBitmapInterpolationMode::NearestNeighbor);
    brush.Stretch(Microsoft::UI::Composition::CompositionStretch::Fill);
    auto visual = compositor.CreateSpriteVisual();
    const auto width = target.ActualWidth(), height = target.ActualHeight();
    visual.Size({static_cast<float>(width > 0 ? width : 320),
                 static_cast<float>(height > 0 ? height : 240)});
    visual.Brush(brush);
    Hosting::ElementCompositionPreview::SetElementChildVisual(target, visual);
}
} // namespace retro_canvas::windows::workshop
