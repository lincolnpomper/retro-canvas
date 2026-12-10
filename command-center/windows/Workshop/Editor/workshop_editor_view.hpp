#pragma once

#include "../../localization.hpp"
#include "workshop_editor_model.hpp"
#include "workshop_layout_list.hpp"
#include <functional>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

namespace retro_canvas::windows::workshop {

struct EditorView {
    winrt::Microsoft::UI::Xaml::Controls::Border frame{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::StackPanel actions{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Grid preview{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Border selection{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock previewStatus{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button save{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock saveStatus{nullptr};
    LayoutListView list;
};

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
                                                   const std::string &)> &changeImage);

} // namespace retro_canvas::windows::workshop
