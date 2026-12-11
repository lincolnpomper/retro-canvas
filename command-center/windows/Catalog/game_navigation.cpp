#include "game_navigation.hpp"
#include <algorithm>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

void updateGameNavigationRow(const NavigationViewItem &item, const Game &game,
                             const ResourceDictionary &resources, const LocalizedText &text,
                             bool paneOpen) {
    std::wstring description = game.title;
    if (game.warnings.empty()) {
        item.InfoBadge(nullptr);
    } else {
        InfoBadge badge;
        badge.Style(resources.Lookup(box_value(L"CautionIconInfoBadgeStyle")).as<Style>());
        badge.Background(
            resources.Lookup(box_value(L"SystemFillColorCautionBackgroundBrush")).as<Brush>());
        badge.Foreground(resources.Lookup(box_value(L"SystemFillColorCautionBrush")).as<Brush>());
        badge.MinWidth(28);
        badge.MinHeight(24);
        badge.Padding(Thickness{5, 4, 5, 4});
        badge.Visibility(paneOpen ? Visibility::Visible : Visibility::Collapsed);
        FontIconSource warning;
        warning.Glyph(L"\uE7BA");
        warning.FontSize(12);
        badge.IconSource(warning);
        item.InfoBadge(badge);
        description += L" - " + text("catalog.warning_title");
    }
    Automation::AutomationProperties::SetName(item, description + L", " + game.system);
    ToolTipService::SetToolTip(item, box_value(description));
}

void populateGameNavigation(const NavigationView &navigation, const std::vector<Game> &games,
                            std::size_t selected, int filter, const ResourceDictionary &resources,
                            const LocalizedText &text) {
    navigation.MenuItems().Clear();
    std::vector<std::wstring> systems;
    for (const auto &game : games) {
        if (filter == 1 && game.system != L"GBA")
            continue;
        if (filter == 2 && game.system != L"SNES")
            continue;
        if (std::find(systems.begin(), systems.end(), game.system) == systems.end())
            systems.push_back(game.system);
    }
    for (const auto &system : systems) {
        NavigationViewItemHeader header;
        header.Content(box_value(system));
        navigation.MenuItems().Append(header);
        for (size_t i = 0; i < games.size(); ++i) {
            if (games[i].system != system)
                continue;
            TextBlock name;
            name.Text(games[i].title);
            name.FontSize(14);
            name.TextWrapping(TextWrapping::NoWrap);
            name.TextTrimming(TextTrimming::CharacterEllipsis);
            name.Visibility(navigation.IsPaneOpen() ? Visibility::Visible : Visibility::Collapsed);
            FontIcon initials;
            initials.FontFamily(FontFamily(L"Segoe UI"));
            initials.FontSize(games[i].initials.size() > 2 ? 12 : 14);
            initials.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
            initials.Glyph(games[i].initials);
            NavigationViewItem item;
            item.HorizontalContentAlignment(HorizontalAlignment::Stretch);
            item.Icon(initials);
            item.Content(name);
            item.Tag(box_value(static_cast<uint32_t>(i)));
            updateGameNavigationRow(item, games[i], resources, text, navigation.IsPaneOpen());
            navigation.MenuItems().Append(item);
            if (i == selected)
                navigation.SelectedItem(item);
        }
    }
}
