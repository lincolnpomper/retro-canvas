#pragma once
#include "workshop_editor_model.hpp"
#include "../../localization.hpp"
#include <functional>
#include <memory>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

namespace retro_canvas::windows::workshop {
struct InspectorView {
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock title{nullptr}, details{nullptr},
        alignment{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::StackPanel position{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::NumberBox x{nullptr}, y{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBox textValue{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock textHelp{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::ComboBox imageValue{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button remove{nullptr};
    std::shared_ptr<bool> updating;
};

InspectorView
makeInspector(const LocalizedText &text, const std::function<void(int, int)> &changePosition,
              const std::function<std::optional<std::string>(const std::string &)> &changeText,
              const std::function<void()> &remove,
              const std::function<void(const std::string &)> &changeImage);
void updateInspector(const InspectorView &view, const EditorState &state,
                     const LocalizedText &text);
} // namespace retro_canvas::windows::workshop
