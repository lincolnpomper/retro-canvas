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
    winrt::Microsoft::UI::Xaml::Controls::TextBlock gameSummary{nullptr};
};

struct GamePreferenceControls {
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock summary{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button chooseSave{nullptr}, clearSave{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::ComboBox scale{nullptr};
};

WorkshopCardControls makeWorkshopCard(
    const Game &game, int scale, const winrt::Microsoft::UI::Xaml::ResourceDictionary &resources,
    const LocalizedText &text, const std::function<void()> &openWorkshop,
    const std::function<void()> &editLayout, const std::function<void(int)> &changeScale);

GameToolsControls
makeGameTools(bool gameTesting, const winrt::Microsoft::UI::Xaml::ResourceDictionary &resources,
              const LocalizedText &text, const std::function<void()> &openFiles,
              const std::function<void()> &testGame, const std::function<void()> &capture,
              const std::function<void()> &sessions, const std::function<void()> &gameSettings);

GamePreferenceControls makeGamePreferenceControls(const LocalizedText &text,
                                                  const std::function<void()> &chooseRom,
                                                  const std::function<void()> &chooseSave,
                                                  const std::function<void()> &clearSave,
                                                  const std::function<void(int)> &changeScale);
