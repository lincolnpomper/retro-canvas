#pragma once
#include "workshop_editor_model.hpp"
#include "../../localization.hpp"
#include <functional>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

namespace retro_canvas::windows::workshop {
using SelectLayoutItem = std::function<void(
    companion::workshop::editor::ItemList, std::optional<companion::workshop::editor::ItemSource>)>;

struct LayoutListView {
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::ComboBox picker{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button add{nullptr};
};

void updateComponentPicker(const LayoutListView &view, const EditorState &state);
LayoutListView makeLayoutList(
    const EditorState &state, const LocalizedText &text,
    const std::function<void(companion::workshop::editor::ItemList)> &changeTab,
    const SelectLayoutItem &selectItem,
    const std::function<void(const std::string &)> &addComponent,
    const std::function<void(companion::workshop::editor::ItemSource, std::size_t)> &moveItem,
    const std::function<void(const std::string &)> &addText,
    const std::function<void(const std::string &)> &addImage,
    const std::function<void()> &refreshImages);
} // namespace retro_canvas::windows::workshop
