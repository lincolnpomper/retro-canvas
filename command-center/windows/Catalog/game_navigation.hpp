#pragma once

#include "game_catalog.hpp"
#include "../localization.hpp"
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

void updateGameNavigationRow(const winrt::Microsoft::UI::Xaml::Controls::NavigationViewItem &item,
                             const Game &game,
                             const winrt::Microsoft::UI::Xaml::ResourceDictionary &resources,
                             const LocalizedText &text, bool paneOpen);
void populateGameNavigation(const winrt::Microsoft::UI::Xaml::Controls::NavigationView &navigation,
                            const std::vector<Game> &games, std::size_t selected, int filter,
                            const winrt::Microsoft::UI::Xaml::ResourceDictionary &resources,
                            const LocalizedText &text);
