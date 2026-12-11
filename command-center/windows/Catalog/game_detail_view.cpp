#define NOMINMAX
#include <windows.h>
#undef FindText
#undef GetCurrentTime
#include "game_detail_view.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

namespace fs = std::filesystem;
using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

namespace {
TextBlock label(const std::wstring &value, double size = 14) {
    TextBlock result;
    result.Text(value);
    result.FontSize(size);
    result.TextWrapping(TextWrapping::Wrap);
    return result;
}

Button button(const std::wstring &value) {
    Button result;
    result.Content(box_value(value));
    return result;
}

Border cardSurface() {
    return Markup::XamlReader::
        Load(LR"(<Border xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" Background="{ThemeResource CardBackgroundFillColorDefaultBrush}" BorderBrush="{ThemeResource CardStrokeColorDefaultBrush}" BorderThickness="1" CornerRadius="8" />)")
            .as<Border>();
}
} // namespace

WorkshopCardControls makeWorkshopCard(const Game &game, int scale,
                                      const ResourceDictionary &resources,
                                      const LocalizedText &text,
                                      const std::function<void()> &openWorkshop,
                                      const std::function<void()> &editLayout,
                                      const std::function<void(int)> &changeScale) {
    WorkshopCardControls result;
    StackPanel card;
    card.Spacing(10);
    card.Padding(Thickness{24, 24, 24, 24});
    card.Children().Append(label(text("ui.workshop"), 13));
    card.Children().Append(label(text("workshop.card_title"), 22));
    card.Children().Append(label(text("workshop.card_description")));
    result.run = button(text("workshop.run_sample_data"));
    result.run.Click([openWorkshop](auto &&, auto &&) { openWorkshop(); });
    result.run.IsEnabled(game.workshopReady);
    ComboBox scales;
    for (int i = 1; i <= 6; ++i)
        scales.Items().Append(box_value(std::to_wstring(i) + L"×"));
    scales.SelectedIndex(scale - 1);
    scales.SelectionChanged([changeScale](auto &&sender, auto &&) {
        changeScale(sender.template as<ComboBox>().SelectedIndex() + 1);
    });
    Automation::AutomationProperties::SetName(scales, text("windows.main.workshop_scale"));
    Grid actions;
    actions.ColumnSpacing(12);
    actions.RowSpacing(8);
    ColumnDefinition runColumn, scaleColumn;
    runColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    scaleColumn.Width(GridLengthHelper::Auto());
    actions.ColumnDefinitions().Append(runColumn);
    actions.ColumnDefinitions().Append(scaleColumn);
    actions.RowDefinitions().Append(RowDefinition());
    actions.RowDefinitions().Append(RowDefinition());
    StackPanel buttons;
    buttons.Orientation(Orientation::Horizontal);
    buttons.Spacing(8);
    auto edit = button(text("workshop.edit_layout"));
    edit.Style(resources.Lookup(box_value(L"AccentButtonStyle")).as<Style>());
    edit.Click([editLayout](auto &&, auto &&) { editLayout(); });
    buttons.Children().Append(edit);
    result.run.HorizontalAlignment(HorizontalAlignment::Left);
    buttons.Children().Append(result.run);
    actions.Children().Append(buttons);
    Grid::SetColumn(scales, 1);
    actions.Children().Append(scales);
    auto weakScale = make_weak(scales);
    actions.SizeChanged([weakScale](auto &&, SizeChangedEventArgs const &e) {
        if (auto scale = weakScale.get()) {
            bool compact = e.NewSize().Width < 260;
            Grid::SetColumn(scale, compact ? 0 : 1);
            Grid::SetRow(scale, compact ? 1 : 0);
        }
    });
    card.Children().Append(actions);
    result.validationWarning = Expander();
    result.validationWarning.Visibility(Visibility::Collapsed);
    result.validation = label(L"", 13);
    result.validation.IsTextSelectionEnabled(true);
    result.validationWarning.Content(result.validation);
    card.Children().Append(result.validationWarning);
    result.frame = cardSurface();
    result.frame.CornerRadius(CornerRadius{12, 12, 12, 12});
    Grid cardLayout;
    ColumnDefinition illustrationColumn, detailsColumn;
    illustrationColumn.Width(GridLengthHelper::FromValueAndType(192, GridUnitType::Pixel));
    detailsColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    cardLayout.ColumnDefinitions().Append(illustrationColumn);
    cardLayout.ColumnDefinitions().Append(detailsColumn);
    Image illustration{nullptr};
    std::vector<wchar_t> exePath(32768);
    auto exeSize = GetModuleFileNameW(nullptr, exePath.data(), static_cast<DWORD>(exePath.size()));
    if (exeSize && exeSize < exePath.size()) {
        auto art = fs::path(std::wstring(exePath.data(), exeSize)).parent_path() / L"artwork" /
                   (game.id + L".png");
        if (!fs::exists(art))
            art = art.parent_path() / L"default.png";
        if (fs::exists(art)) {
            Image image;
            illustration = image;
            image.Width(160);
            image.Height(110);
            image.Stretch(Stretch::Uniform);
            image.HorizontalAlignment(HorizontalAlignment::Center);
            image.VerticalAlignment(VerticalAlignment::Center);
            Automation::AutomationProperties::SetName(
                image,
                formatLocalized(text("windows.artwork.accessibility"), {{L"game", game.title}}));
            image.Source(Imaging::BitmapImage(
                Windows::Foundation::Uri(L"file:///" + art.generic_wstring())));
            cardLayout.Children().Append(image);
        }
    }
    if (illustration) {
        auto weakImage = make_weak(illustration);
        auto weakColumn = make_weak(illustrationColumn);
        cardLayout.SizeChanged([weakImage, weakColumn](auto &&, SizeChangedEventArgs const &e) {
            auto image = weakImage.get();
            auto column = weakColumn.get();
            if (!image || !column)
                return;
            const bool compact = e.NewSize().Width < 440;
            image.Visibility(compact ? Visibility::Collapsed : Visibility::Visible);
            column.Width(
                GridLengthHelper::FromValueAndType(compact ? 0 : 192, GridUnitType::Pixel));
        });
    }
    Grid::SetColumn(card, 1);
    cardLayout.Children().Append(card);
    result.frame.Child(cardLayout);
    return result;
}

GameToolsControls makeGameTools(bool gameTesting, const ResourceDictionary &resources,
                                const LocalizedText &text, const std::function<void()> &openFiles,
                                const std::function<void()> &testGame,
                                const std::function<void()> &capture,
                                const std::function<void()> &sessions,
                                const std::function<void()> &gameSettings) {
    GameToolsControls result;
    result.grid = Grid();
    result.grid.ColumnSpacing(12);
    result.grid.RowSpacing(12);
    ColumnDefinition firstColumn, secondColumn;
    firstColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    secondColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    result.grid.ColumnDefinitions().Append(firstColumn);
    result.grid.ColumnDefinitions().Append(secondColumn);
    for (int i = 0; i < 4; ++i)
        result.grid.RowDefinitions().Append(RowDefinition());
    auto makeTile = [&](const std::wstring &heading, const std::wstring &detail, int column,
                        int row, Border *frameOut = nullptr) {
        StackPanel body;
        body.Spacing(4);
        auto name = label(heading, 16);
        name.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
        body.Children().Append(name);
        body.Children().Append(label(detail, 12));
        Button tile;
        tile.Style(resources.Lookup(box_value(L"SubtleButtonStyle")).as<Style>());
        tile.Content(body);
        tile.HorizontalAlignment(HorizontalAlignment::Stretch);
        tile.HorizontalContentAlignment(HorizontalAlignment::Left);
        tile.Padding(Thickness{16, 14, 16, 14});
        tile.CornerRadius(CornerRadius{8, 8, 8, 8});
        Automation::AutomationProperties::SetName(tile, heading + L". " + detail);
        auto frame = cardSurface();
        frame.Child(tile);
        Grid::SetColumn(frame, column);
        Grid::SetRow(frame, row);
        result.grid.Children().Append(frame);
        if (frameOut)
            *frameOut = frame;
        return tile;
    };
    auto open = makeTile(text("windows.main.open_files"),
                         text("windows.main.layout_components_images_and_sample_data"), 0, 0);
    open.Click([openFiles](auto &&, auto &&) { openFiles(); });
    Border gameFrame{nullptr};
    result.game = makeTile(text("ui.test_with_game"),
                           text("windows.main.uses_a_copy_of_your_game_files"), 1, 0, &gameFrame);
    result.game.IsEnabled(gameTesting);
    result.game.Click([testGame](auto &&, auto &&) { testGame(); });
    result.gameSummary = result.game.Content().as<StackPanel>().Children().GetAt(1).as<TextBlock>();
    result.gameSummary.TextWrapping(TextWrapping::NoWrap);
    result.gameSummary.TextTrimming(TextTrimming::CharacterEllipsis);
    gameFrame.Child(nullptr);
    Grid gameRow;
    ColumnDefinition gameColumn, settingsColumn;
    gameColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    settingsColumn.Width(GridLengthHelper::Auto());
    gameRow.ColumnDefinitions().Append(gameColumn);
    gameRow.ColumnDefinitions().Append(settingsColumn);
    gameRow.Children().Append(result.game);
    Button gameSettingsButton;
    gameSettingsButton.Content(SymbolIcon(Symbol::Setting));
    gameSettingsButton.Style(resources.Lookup(box_value(L"SubtleButtonStyle")).as<Style>());
    gameSettingsButton.Margin(Thickness{0, 0, 8, 0});
    gameSettingsButton.VerticalAlignment(VerticalAlignment::Center);
    Automation::AutomationProperties::SetName(gameSettingsButton,
                                              text("windows.game_preferences.settings"));
    ToolTipService::SetToolTip(gameSettingsButton,
                               box_value(text("windows.game_preferences.settings")));
    gameSettingsButton.Click([gameSettings](auto &&, auto &&) { gameSettings(); });
    Grid::SetColumn(gameSettingsButton, 1);
    gameRow.Children().Append(gameSettingsButton);
    gameFrame.Child(gameRow);
    auto captureTile =
        makeTile(text("ui.capture_screens"), text("windows.capture.choose_description"), 0, 1);
    captureTile.Click([capture](auto &&, auto &&) { capture(); });
    auto sessionsTile = makeTile(text("windows.main.manage_test_sessions"),
                                 text("windows.main.review_and_move_saved_sessions"), 1, 1);
    sessionsTile.Click([sessions](auto &&, auto &&) { sessions(); });
    auto a = make_weak(open.Parent().as<Border>()), b = make_weak(gameFrame),
         c = make_weak(captureTile.Parent().as<Border>()),
         d = make_weak(sessionsTile.Parent().as<Border>());
    auto second = make_weak(secondColumn);
    result.grid.SizeChanged([a, b, c, d, second](auto &&, SizeChangedEventArgs const &e) {
        auto t0 = a.get(), t1 = b.get(), t2 = c.get(), t3 = d.get();
        auto column = second.get();
        if (!t0 || !t1 || !t2 || !t3 || !column)
            return;
        bool compact = e.NewSize().Width < 600;
        column.Width(GridLengthHelper::FromValueAndType(
            compact ? 0 : 1, compact ? GridUnitType::Pixel : GridUnitType::Star));
        Grid::SetColumn(t1, compact ? 0 : 1);
        Grid::SetRow(t1, compact ? 1 : 0);
        Grid::SetRow(t2, compact ? 2 : 1);
        Grid::SetColumn(t3, compact ? 0 : 1);
        Grid::SetRow(t3, compact ? 3 : 1);
    });
    return result;
}

GamePreferenceControls makeGamePreferenceControls(const LocalizedText &text,
                                                  const std::function<void()> &chooseRom,
                                                  const std::function<void()> &chooseSave,
                                                  const std::function<void()> &clearSave,
                                                  const std::function<void(int)> &changeScale) {
    GamePreferenceControls result;
    result.panel = StackPanel();
    result.panel.Spacing(16);
    result.summary = label(L"", 13);
    result.panel.Children().Append(result.summary);
    StackPanel fileActions;
    fileActions.Spacing(8);
    auto choose = button(text("ui.choose_rom"));
    choose.Click([chooseRom](auto &&, auto &&) { chooseRom(); });
    fileActions.Children().Append(choose);
    StackPanel saveActions;
    saveActions.Orientation(Orientation::Horizontal);
    saveActions.Spacing(8);
    result.chooseSave = button(text("windows.main.choose_save"));
    result.chooseSave.Click([chooseSave](auto &&, auto &&) { chooseSave(); });
    saveActions.Children().Append(result.chooseSave);
    result.clearSave = button(text("windows.main.remove_save_selection"));
    result.clearSave.Click([clearSave](auto &&, auto &&) { clearSave(); });
    saveActions.Children().Append(result.clearSave);
    fileActions.Children().Append(saveActions);
    result.panel.Children().Append(fileActions);
    result.panel.Children().Append(label(text("ui.game_scale"), 14));
    result.scale = ComboBox();
    for (int i = 1; i <= 6; ++i)
        result.scale.Items().Append(box_value(std::to_wstring(i) + L"×"));
    result.scale.SelectionChanged([changeScale](auto &&sender, auto &&) {
        changeScale(sender.template as<ComboBox>().SelectedIndex() + 1);
    });
    result.panel.Children().Append(result.scale);
    return result;
}
