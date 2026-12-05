#pragma once
#include "game_catalog.hpp"
#include "../localization.hpp"
#include <functional>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

struct WorkshopCardControls {
    winrt::Microsoft::UI::Xaml::Controls::Border frame{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button run{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Expander validationWarning{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock validation{nullptr};
};

struct GameToolsControls {
    winrt::Microsoft::UI::Xaml::Controls::Grid grid{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button game{nullptr};
};

WorkshopCardControls makeWorkshopCard(const Game& game, int scale,
    const winrt::Microsoft::UI::Xaml::ResourceDictionary& resources, const LocalizedText& text,
    const std::function<void()>& openWorkshop, const std::function<void(int)>& changeScale);

GameToolsControls makeGameTools(bool gameTesting, const winrt::Microsoft::UI::Xaml::ResourceDictionary& resources,
    const LocalizedText& text, const std::function<void()>& openFiles, const std::function<void()>& testGame,
    const std::function<void()>& capture, const std::function<void()>& sessions);
