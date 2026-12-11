#pragma once
#include "../../localization.hpp"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>

namespace retro_canvas::windows::workshop {
struct CanvasPanel {
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Grid preview{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Border selection{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock status{nullptr};
};

CanvasPanel makeCanvasPanel(const LocalizedText &text);
void showCanvasPreview(const winrt::Microsoft::UI::Xaml::Controls::Grid &target,
                       const winrt::Microsoft::UI::Xaml::Media::LoadedImageSurface &surface);
} // namespace retro_canvas::windows::workshop
