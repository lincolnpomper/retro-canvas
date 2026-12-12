#define NOMINMAX
#include "localized_error.hpp"
#include "build_info.hpp"
#include <windows.h>
#include <appmodel.h>
#include <shellapi.h>
#include <commctrl.h>
#undef FindText
#undef GetCurrentTime
#include <microsoft.ui.xaml.window.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <thread>
#include <chrono>
#include <utility>
#include "runtime_diagnostics.hpp"
#include "game_catalog.hpp"
#include "game_files_dialog.hpp"
#include "game_navigation.hpp"
#include "game_detail_view.hpp"
#include "game_attention.hpp"
#include "Runtime/console_capture.hpp"
#include "Runtime/workshop_process.hpp"
#include "session_actions.hpp"
#include "workspace_watch.hpp"
#include "game_preferences.hpp"
#include "game_file_picker.hpp"
#include "game_session_actions.hpp"
#include "layout_validation.hpp"
#include "layout_validation_actions.hpp"
#include "Workspace/all_layout_validation.hpp"
#include "Workshop/Editor/workshop_editor_controller.hpp"
#include "Workshop/Editor/workshop_editor_view.hpp"
#include "app_settings.hpp"
#include "settings_actions.hpp"
#include "workspace_actions.hpp"
#include <nlohmann/json.hpp>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Windows.UI.Xaml.Interop.h>

// Bootstrap pattern adapted from Microsoft's MIT-licensed winappCli C++ WinUI sample.
#include "windows_app_runtime.hpp"
namespace fs = std::filesystem;
using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

namespace {
nlohmann::json catalog;

std::wstring appText(const char *key) {
    const auto &strings = std::as_const(catalog);
    const auto item = strings.find(key);
    if (item != strings.end() && item->is_string())
        return winrt::to_hstring(item->get<std::string>()).c_str();
    OutputDebugStringA("Missing localization key: ");
    OutputDebugStringA(key);
    OutputDebugStringA("\n");
    return winrt::to_hstring(key).c_str();
}

std::wstring displayError(const std::exception &error) {
    return localizedException(error, appText, [](const std::string &value) {
        return std::wstring(winrt::to_hstring(value).c_str());
    });
}

void loadLocalization(const fs::path &directory) {
    std::ifstream input(directory / L"command-center/localization/en.json");
    if (!input)
        throw LocalizedError("windows.errors.localization_catalog_is_unavailable");
    auto parsed = nlohmann::json::parse(input);
    if (!parsed.is_object())
        throw LocalizedError("windows.errors.localization_catalog_is_invalid");
    catalog = std::move(parsed);
}
} // namespace

struct App : ApplicationT<App, Microsoft::UI::Xaml::Markup::IXamlMetadataProvider> {
    Microsoft::UI::Xaml::XamlTypeInfo::XamlControlsXamlMetaDataProvider metadata{};

    Microsoft::UI::Xaml::Markup::IXamlType
    GetXamlType(Windows::UI::Xaml::Interop::TypeName const &name) {
        return metadata.GetXamlType(name);
    }

    Microsoft::UI::Xaml::Markup::IXamlType GetXamlType(hstring const &name) {
        return metadata.GetXamlType(name);
    }

    com_array<Microsoft::UI::Xaml::Markup::XmlnsDefinition> GetXmlnsDefinitions() {
        return metadata.GetXmlnsDefinitions();
    }

    Window window{nullptr};
    NavigationView navigation{nullptr};
    StackPanel content{nullptr};
    TextBlock status{nullptr}, validation{nullptr}, monitorStatus{nullptr},
        preferenceSummary{nullptr}, gameTileSummary{nullptr};
    ComboBox filter{nullptr}, gameScale{nullptr};
    Button chooseSaveButton{nullptr}, clearSaveButton{nullptr}, retryValidation{nullptr};
    Expander validationWarning{nullptr};
    InfoBar gameAttention{nullptr};
    Button sidebarRefresh{nullptr};
    TextBlock gameAttentionMessage{nullptr};
    Button gameAttentionSettings{nullptr};
    Button gameAttentionWorkspaceUpdate{nullptr};
    std::vector<Game> games;
    size_t selected = 0;
    fs::path root, toolRoot, gameSessionPath;
    HANDLE workshop = nullptr, gameSession = nullptr;
    int workshopScale = 2;
    std::wstring workshopTitle, startupWarning, gameSessionTitle;
    uint64_t workshopGeneration = 0;
    uint64_t validationGeneration = 0;
    uint64_t watcherGeneration = 0;
    uint64_t gameSessionGeneration = 0;
    bool updatingNavigation = false;
    bool packaged = false;
    bool capturingConsole = false;
    bool deployingConsole = false;
    bool validatingAllLayouts = false;
    std::shared_ptr<retro_canvas::windows::workshop::EditorController> workshopEditor;
    std::unique_ptr<WorkspaceWatch> watcher;

    ~App() {
        if (workshop)
            CloseHandle(workshop);
        if (gameSession)
            CloseHandle(gameSession);
    }

    static TextBlock label(std::wstring const &value, double size = 14) {
        TextBlock t;
        t.Text(value);
        t.FontSize(size);
        t.TextWrapping(TextWrapping::Wrap);
        return t;
    }

    static Button button(std::wstring const &value) {
        Button b;
        b.Content(box_value(value));
        return b;
    }

    static std::wstring wide(std::string const &s) {
        return to_hstring(s).c_str();
    }

    static fs::path envPath(const wchar_t *name) {
        DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
        if (!size)
            throw LocalizedError("windows.errors.required_windows_environment_path_is_unavailable");
        std::wstring value(size, L'\0');
        if (!GetEnvironmentVariableW(name, value.data(), size))
            throw LocalizedError("windows.errors.cannot_read_windows_environment_path");
        value.resize(wcslen(value.c_str()));
        return fs::path(value);
    }

    static fs::path settingsFile() {
        return envPath(L"APPDATA") / L"Retro Canvas/settings.json";
    }

    static fs::path preferencesFile() {
        return envPath(L"APPDATA") / L"Retro Canvas/game-test-settings.json";
    }

    static std::wstring quoteArg(const std::wstring &value) {
        std::wstring result = L"\"";
        size_t slashes = 0;
        for (auto ch : value) {
            if (ch == L'\\') {
                ++slashes;
                continue;
            }
            if (ch == L'\"') {
                result.append(slashes * 2 + 1, L'\\');
                result += ch;
            } else {
                result.append(slashes, L'\\');
                result += ch;
            }
            slashes = 0;
        }
        result.append(slashes * 2, L'\\');
        return result + L'\"';
    }

    void chooseRom() {
        if (games.empty())
            return;
        const auto selectedRom = chooseGameFile(GameFileKind::rom, appText);
        if (!selectedRom)
            return;
        const fs::path rom = *selectedRom, workspace = root, cli = cliPath();
        auto gameId = games[selected].id;
        auto gameTitle = games[selected].title;
        auto weak = get_weak();
        auto dispatcher = window.DispatcherQueue();
        status.Text(appText("message.checking_rom_hash"));
        std::thread([weak, dispatcher, rom, workspace, cli, gameId, gameTitle] {
            bool matched = false;
            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
            HANDLE reader = nullptr, writer = nullptr;
            if (CreatePipe(&reader, &writer, &security, 0)) {
                SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
                std::wstring cmd = quoteArg(cli.wstring()) + L" --workspace " +
                                   quoteArg(workspace.wstring()) + L" rom identify " +
                                   quoteArg(rom.wstring()) + L" --expected " + quoteArg(gameId) +
                                   L" --json";
                STARTUPINFOW si{};
                si.cb = sizeof(si);
                si.dwFlags = STARTF_USESTDHANDLES;
                si.hStdOutput = writer;
                si.hStdError = writer;
                si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
                PROCESS_INFORMATION pi{};
                bool started =
                    CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW, nullptr, workspace.c_str(), &si, &pi) != FALSE;
                CloseHandle(writer);
                if (started) {
                    CloseHandle(pi.hThread);
                    std::string output;
                    char buffer[4096];
                    DWORD count = 0;
                    while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count)
                        output.append(buffer, count);
                    WaitForSingleObject(pi.hProcess, INFINITE);
                    DWORD code = 1;
                    GetExitCodeProcess(pi.hProcess, &code);
                    CloseHandle(pi.hProcess);
                    try {
                        auto result = nlohmann::json::parse(output);
                        matched = code == 0 && result.value("matched", false) &&
                                  result.value("expected", std::string()) == to_string(gameId) &&
                                  result.at("game").at("id") == to_string(gameId);
                    } catch (...) {
                    }
                }
                CloseHandle(reader);
            }
            dispatcher.TryEnqueue([weak, matched, rom, gameId, gameTitle] {
                auto self = weak.get();
                if (!self)
                    return;
                if (!matched) {
                    if (!self->games.empty() && self->games[self->selected].id == gameId &&
                        self->status)
                        self->status.Text(appText("windows.main.rom_was_not_changed"));
                    MessageBoxW(GetActiveWindow(), appText("windows.rom.not_verified").c_str(),
                                appText("windows.app_name").c_str(), MB_OK | MB_ICONWARNING);
                    return;
                }
                try {
                    saveGameRomPreference(preferencesFile(), to_string(gameId), rom);
                    if (!self->games.empty() && self->games[self->selected].id == gameId) {
                        self->refreshGamePreferences();
                        self->status.Text(formatLocalized(appText("windows.rom.verified_saved"),
                                                          {{L"game", gameTitle}}));
                    }
                } catch (const std::exception &e) {
                    auto message = formatLocalized(appText("errors.save_game_settings"),
                                                   {{L"error", displayError(e)}});
                    MessageBoxW(GetActiveWindow(), message.c_str(),
                                appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR);
                }
            });
        }).detach();
    }

    std::optional<GamePreference> currentGamePreference() const {
        if (games.empty())
            return std::nullopt;
        return readGamePreference(preferencesFile(), to_string(games[selected].id));
    }

    void refreshGamePreferences() {
        try {
            const auto pref = currentGamePreference();
            if (gameTileSummary)
                gameTileSummary.Text(
                    pref ? formatLocalized(appText("ui.saved_rom_scale"),
                                           {{L"name", pref->rom.filename().wstring()},
                                            {L"scale", std::to_wstring(pref->scale)}})
                         : appText("ui.choose_rom_save"));
            if (!preferenceSummary || !gameScale)
                return;
            gameScale.IsEnabled(pref.has_value());
            chooseSaveButton.IsEnabled(pref.has_value());
            clearSaveButton.IsEnabled(pref && pref->save.has_value());
            clearSaveButton.Visibility(pref && pref->save.has_value() ? Visibility::Visible
                                                                      : Visibility::Collapsed);
            if (!pref) {
                preferenceSummary.Text(
                    appText("windows.main.no_rom_selected_choose_a_rom_to_configure_this_game"));
                gameScale.SelectedIndex(-1);
                return;
            }
            preferenceSummary.Text(formatLocalized(
                appText("windows.game_preferences.summary"),
                {{L"rom", pref->rom.wstring()},
                 {L"save", pref->save ? pref->save->wstring() : appText("windows.main.none")}}));
            if (gameScale.SelectedIndex() != pref->scale - 1)
                gameScale.SelectedIndex(pref->scale - 1);
        } catch (const std::exception &e) {
            if (gameTileSummary)
                gameTileSummary.Text(formatLocalized(appText("errors.read_game_settings"),
                                                     {{L"error", displayError(e)}}));
            if (preferenceSummary)
                preferenceSummary.Text(formatLocalized(appText("errors.read_game_settings"),
                                                       {{L"error", displayError(e)}}));
            if (gameScale)
                gameScale.IsEnabled(false);
            if (chooseSaveButton)
                chooseSaveButton.IsEnabled(false);
            if (clearSaveButton)
                clearSaveButton.IsEnabled(false);
        }
    }

    void chooseSave() {
        try {
            auto pref = currentGamePreference();
            if (!pref)
                return;
            const auto file = chooseGameFile(GameFileKind::save, appText);
            if (!file)
                return;
            saveGameSavePreference(preferencesFile(), to_string(games[selected].id), *pref, *file);
            refreshGamePreferences();
            status.Text(appText("windows.main.save_selected_game_testing_uses_a_copy"));
        } catch (const std::exception &e) {
            auto message = formatLocalized(appText("errors.save_game_settings"),
                                           {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(),
                        MB_OK | MB_ICONERROR);
        }
    }

    void clearSave() {
        try {
            auto pref = currentGamePreference();
            if (!pref)
                return;
            saveGameSavePreference(preferencesFile(), to_string(games[selected].id), *pref,
                                   std::nullopt);
            refreshGamePreferences();
            status.Text(appText("windows.main.save_selection_cleared"));
        } catch (const std::exception &e) {
            auto message = formatLocalized(appText("errors.save_game_settings"),
                                           {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(),
                        MB_OK | MB_ICONERROR);
        }
    }

    void changeGameScale(int scale) {
        if (scale < 1 || scale > 6 || games.empty())
            return;
        try {
            if (!saveGameScalePreference(preferencesFile(), to_string(games[selected].id), scale))
                return;
            status.Text(appText("windows.main.game_scale_saved"));
        } catch (const std::exception &e) {
            auto message = formatLocalized(appText("windows.game_scale.save_failed"),
                                           {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(),
                        MB_OK | MB_ICONERROR);
            refreshGamePreferences();
        }
    }

    void launchGame() {
        if (games.empty())
            return;
        if (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT) {
            status.Text(appText("windows.main.a_game_test_is_already_running"));
            return;
        }
        if (gameSession) {
            CloseHandle(gameSession);
            gameSession = nullptr;
        }
        if (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) {
            status.Text(appText("windows.main.close_workshop_before_starting_a_game_test"));
            return;
        }
        try {
            const auto current = readSelectedCatalog();
            if (current.layout != games[selected].layout || !current.gameTesting)
                throw LocalizedError("windows.errors.game_test_prerequisites_are_unavailable_check_"
                                     "the_game_files_and_refre");
            const auto pref = currentGamePreference();
            if (!pref || !fs::is_regular_file(pref->rom))
                throw LocalizedError("windows.errors.choose_a_valid_rom_first");
            if (pref->save && !fs::is_regular_file(*pref->save))
                throw LocalizedError("windows.errors.the_selected_save_file_is_unavailable");
            const auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
            const auto retroarch = fs::u8path(settings.at("retroarch").get<std::string>());
            const auto cores = fs::u8path(settings.at("retroarch_cores").get<std::string>());
            const auto sessions = fs::u8path(settings.at("test_sessions").get<std::string>());
            const auto cli = cliPath();
            if (!fs::is_regular_file(cli))
                throw LocalizedError("windows.errors.the_development_cli_is_unavailable");
            const RuntimePaths paths{
                cli,   cli.parent_path() / L"retro-canvas.exe",        retroarch,
                cores, current.layout.parent_path() / L"profile.json", sessions};
            const auto issues = checkGameRuntime(paths);
            if (!issues.empty())
                throw std::runtime_error(to_string(hstring(runtimeMessage(issues.front()))));
            const auto process = startGameSession({root, cli, pref->rom, retroarch, cores, sessions,
                                                   games[selected].id, pref->scale, pref->save},
                                                  quoteArg);
            gameSession = process.process;
            gameSessionTitle = games[selected].title;
            gameSessionPath.clear();
            const auto generation = ++gameSessionGeneration;
            if (!process.monitor) {
                status.Text(
                    appText("windows.main.game_test_started_but_its_progress_cannot_be_displayed"));
                return;
            }
            auto weak = get_weak();
            auto dispatcher = window.DispatcherQueue();
            status.Text(formatLocalized(appText("windows.game_test.starting"),
                                        {{L"game", gameSessionTitle}}));
            std::thread([weak, dispatcher, generation, process] {
                monitorGameSession(
                    process.reader, process.monitor,
                    [weak, dispatcher, generation](const fs::path &sessionPath) {
                        try {
                            if (!dispatcher.TryEnqueue([weak, generation, sessionPath] {
                                    if (auto self = weak.get();
                                        self && self->gameSessionGeneration == generation) {
                                        self->gameSessionPath = sessionPath;
                                        if (self->status)
                                            self->status.Text(
                                                appText("windows.main.game_test_running_close_the_"
                                                        "game_or_panel_to_end_it"));
                                    }
                                }))
                                OutputDebugStringW(
                                    L"Could not dispatch game session start status.\n");
                        } catch (const winrt::hresult_error &) {
                            OutputDebugStringW(L"Could not dispatch game session start status.\n");
                        }
                    },
                    [weak, dispatcher, generation](DWORD code, bool startedEvent,
                                                   const std::string &detail) {
                        try {
                            if (!dispatcher.TryEnqueue([weak, generation, code, startedEvent,
                                                        detail] {
                                    auto self = weak.get();
                                    if (!self || self->gameSessionGeneration != generation)
                                        return;
                                    self->gameSessionPath.clear();
                                    if (!self->status)
                                        return;
                                    if (code == 0 && startedEvent)
                                        self->status.Text(
                                            appText("windows.main.game_test_completed"));
                                    else
                                        self->status.Text(appText("windows.main.game_test_failed") +
                                                          (detail.empty() ? std::wstring()
                                                                          : L" " + wide(detail)));
                                }))
                                OutputDebugStringW(
                                    L"Could not dispatch game session completion status.\n");
                        } catch (const winrt::hresult_error &) {
                            OutputDebugStringW(
                                L"Could not dispatch game session completion status.\n");
                        }
                    });
            }).detach();
        } catch (const std::exception &e) {
            status.Text(formatLocalized(appText("windows.game_test.start_failed"),
                                        {{L"error", displayError(e)}}));
        }
    }

    static fs::path executableDirectory() {
        std::vector<wchar_t> path(32768);
        DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!size || size >= path.size())
            throw LocalizedError("windows.errors.cannot_locate_the_application_directory");
        return fs::path(std::wstring(path.data(), size)).parent_path();
    }

    fs::path cliPath() const {
        return packaged ? toolRoot / L"bin/retro-canvas-cli.exe"
                        : toolRoot / L"build/native/retro-canvas-cli.exe";
    }

    WorkspaceActions workspaceActions() {
        return {toolRoot,
                packaged,
                [this] {
                    return (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) ||
                           (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT);
                },
                [this] {
                    return (workshop && WaitForSingleObject(workshop, 0) != WAIT_OBJECT_0) ||
                           (gameSession && WaitForSingleObject(gameSession, 0) != WAIT_OBJECT_0);
                },
                [] { return envPath(L"APPDATA") / L"Retro Canvas/logs"; },
                [this](const char *key, const wchar_t *fallback) { return text(key, fallback); },
                [this](const RuntimeIssue &issue) { return runtimeMessage(issue); }};
    }

    std::wstring text(const char *key, const wchar_t *fallback) const {
        (void)fallback;
        return appText(key);
    }

    std::wstring runtimeMessage(const RuntimeIssue &issue) const {
        std::map<std::wstring, std::wstring> values;
        for (const auto &[key, value] : issue.parameters) {
            values.emplace(wide(key), wide(value));
        }
        return formatLocalizedValues(text(issue.messageKey.c_str(), wide(issue.messageKey).c_str()),
                                     values);
    }

    void validate() {
        if (games.empty())
            return;
        const auto generation = ++validationGeneration;
        const auto cli = cliPath();
        const auto workspace = root;
        const auto gameId = games[selected].id;
        if (validationWarning)
            validationWarning.Visibility(Visibility::Collapsed);
        auto weak = get_weak();
        auto dispatcher = window.DispatcherQueue();
        std::thread([weak, dispatcher, cli, workspace, gameId, generation] {
            const auto report =
                runLayoutValidation(cli, workspace, gameId, quoteArg, appText, wide);
            const auto state = report.state;
            const auto result = report.details;
            dispatcher.TryEnqueue([weak, generation, state, result] {
                if (auto self = weak.get(); self && self->validationGeneration == generation &&
                                            self->validation && self->validationWarning) {
                    if (state == ValidationResult::valid) {
                        self->validationWarning.Visibility(Visibility::Collapsed);
                        return;
                    }
                    const bool issues = state == ValidationResult::issues;
                    StackPanel header;
                    header.Orientation(Orientation::Horizontal);
                    header.Spacing(8);
                    SymbolIcon icon(Symbol::Important);
                    header.Children().Append(icon);
                    header.Children().Append(label(issues ? appText("ui.layout_issues_found")
                                                          : appText("ui.validation_unavailable"),
                                                   13));
                    self->validationWarning.Header(header);
                    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
                        self->validationWarning, issues ? appText("ui.layout_issues_found")
                                                        : appText("ui.validation_unavailable"));
                    self->validation.Text(issues
                                              ? (result.empty() ? std::wstring{} : result.substr(1))
                                              : appText("windows.validation.unavailable_detail"));
                    self->validationWarning.Visibility(Visibility::Visible);
                }
            });
        }).detach();
    }

    std::vector<Game> readCatalog(const std::wstring &game = {}) const {
        return readGameCatalog(cliPath(), root, game, quoteArg);
    }

    Game readSelectedCatalog() {
        auto &listed = games[selected];
        bool markerChanged = false;
        auto current = refreshSelectedGame(listed, readCatalog(listed.id), markerChanged);
        if (markerChanged) {
            for (const auto &entry : navigation.MenuItems()) {
                auto item = entry.try_as<NavigationViewItem>();
                if (item && item.Tag() && unbox_value<uint32_t>(item.Tag()) == selected) {
                    updateGameNavigationRow(item, listed, Resources(), appText,
                                            navigation.IsPaneOpen());
                    break;
                }
            }
        }
        return current;
    }

    std::wstring catalogError;

    void load() {
        catalogError.clear();
        try {
            games = readCatalog();
        } catch (const std::exception &e) {
            games.clear();
            catalogError = formatLocalized(appText("windows.catalog.load_failed"),
                                           {{L"error", displayError(e)}});
        }
        std::sort(games.begin(), games.end(),
                  [](auto const &a, auto const &b) { return a.title < b.title; });
        selected = 0;
    }

    void launch() {
        if (games.empty())
            return;
        if (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT) {
            status.Text(appText("windows.main.close_the_game_test_before_opening_workshop"));
            return;
        }
        if (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) {
            status.Text(
                appText("windows.main.a_workshop_is_already_open_close_it_before_opening_anot"));
            return;
        }
        try {
            const auto current = readSelectedCatalog();
            if (current.layout != games[selected].layout || !current.workshopReady)
                throw LocalizedError("windows.errors.workshop_resources_are_unavailable_check_the_"
                                     "game_files_and_refresh_th");
        } catch (const std::exception &e) {
            status.Text(displayError(e));
            return;
        }
        if (workshop) {
            CloseHandle(workshop);
            workshop = nullptr;
        }
        auto cli = cliPath();
        if (!fs::exists(cli)) {
            status.Text(appText("windows.main.workshop_cli_not_found_build_the_windows_cli_first"));
            return;
        }
        const auto process = startWorkshopProcess(cli, root, games[selected].id, workshopScale);
        if (!process.process) {
            status.Text(appText("windows.main.could_not_start_workshop"));
            return;
        }
        workshop = process.process;
        workshopTitle = games[selected].title;
        status.Text(
            formatLocalized(appText("windows.workshop.starting"), {{L"game", workshopTitle}}));
        auto generation = ++workshopGeneration;
        if (process.monitor) {
            auto weak = get_weak();
            auto dispatcher = window.DispatcherQueue();
            std::thread([weak, dispatcher, generation, monitor = process.monitor] {
                const DWORD code = waitForWorkshopProcess(monitor);
                dispatcher.TryEnqueue([weak, generation, code] {
                    if (auto self = weak.get();
                        self && self->workshopGeneration == generation && self->status)
                        self->status.Text(formatLocalized(
                            appText(code == 0 ? "status.finished" : "status.failed"),
                            {{L"title", appText("message.workshop")},
                             {L"code", std::to_wstring(code)}}));
                });
            }).detach();
        } else
            status.Text(appText("windows.workshop.monitor_unavailable"));
    }

    void refreshGames() {
        if (workshopEditor->editor)
            return;
        const auto id = games.empty() ? std::wstring{} : games[selected].id;
        load();
        auto game = std::find_if(games.begin(), games.end(),
                                 [&](const Game &item) { return item.id == id; });
        if (game != games.end())
            selected = static_cast<size_t>(game - games.begin());
        showGames();
        showGame();
    }

    void openWorkshopEditor() {
        if (games.empty())
            return;
        try {
            const auto current = readSelectedCatalog();
            if (current.layout.empty() || current.layout != games[selected].layout)
                throw LocalizedError(
                    "windows.errors.the_indexed_layout_changed_refresh_games_to_continue");
            workshopEditor->open(current, root);
        } catch (const std::exception &error) {
            if (status)
                status.Text(formatLocalized(appText("workshop.load_failed"),
                                            {{L"error", displayError(error)}}));
        }
    }

    void showGame() {
        ++validationGeneration;
        ++watcherGeneration;
        watcher.reset();
        content.Children().Clear();
        if (games.empty()) {
            workshopEditor->clearEditorPreview();
            workshopEditor->editor.reset();
            updateSidebarLock();
            const std::wstring emptyMessage =
                root.empty() ? (packaged ? appText("windows.main.no_workspace_selected_open_"
                                                   "settings_to_create_or_select")
                                         : appText("windows.main.no_workspace_found_this_"
                                                   "development_build_needs_the_ret"))
                             : appText("windows.main.no_games_are_registered_in_this_workspace");
            content.Children().Append(label(
                !catalogError.empty() ? catalogError
                                      : (!startupWarning.empty() ? startupWarning : emptyMessage),
                18));

            return;
        }
        auto g = games[selected];
        if (workshopEditor->editor && (workshopEditor->editor->context.profile != to_string(g.id) ||
                                       workshopEditor->editor->context.workspace != root ||
                                       workshopEditor->editor->context.layout != g.layout)) {
            workshopEditor->clearEditorPreview();
            workshopEditor->editor.reset();
        }
        updateSidebarLock();
        std::wstring selectedError;
        if (!g.layout.empty()) {
            try {
                auto current = readSelectedCatalog();
                if (current.layout != g.layout)
                    throw LocalizedError(
                        "windows.errors.the_indexed_layout_changed_refresh_games_to_continue");
                g = std::move(current);
            } catch (const std::exception &e) {
                selectedError = displayError(e);
                g.workshopReady = false;
                g.gameTesting = false;
            }
        }
        Grid heading;
        heading.ColumnSpacing(16);
        ColumnDefinition titleColumn, systemColumn;
        titleColumn.Width(GridLengthHelper::Auto());
        systemColumn.Width(GridLengthHelper::Auto());
        heading.ColumnDefinitions().Append(titleColumn);
        heading.ColumnDefinitions().Append(systemColumn);
        auto title = label(g.title, 32);
        title.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
        heading.Children().Append(title);
        auto system = label(g.system, 16);
        system.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(system, 1);
        heading.Children().Append(system);
        content.Children().Append(heading);
        auto weakTitle = make_weak(title);
        auto weakSystem = make_weak(system);
        heading.SizeChanged([weakTitle, weakSystem](auto &&, SizeChangedEventArgs const &args) {
            if (auto title = weakTitle.get())
                if (auto system = weakSystem.get())
                    title.MaxWidth(std::max(0.0, static_cast<double>(args.NewSize().Width) -
                                                     system.ActualWidth() - 16.0));
        });
        ContentControl editorActions{nullptr};
        if (workshopEditor->editor) {
            editorActions = ContentControl();
            editorActions.HorizontalContentAlignment(HorizontalAlignment::Stretch);
            content.Children().Append(editorActions);
        } else
            content.Children().Append(
                label(appText("ui.design_preview_and_validate_this_games_panel"), 16));

        gameAttention = InfoBar();
        gameAttention.Title(appText("ui.some_features_need_attention"));
        gameAttention.Severity(InfoBarSeverity::Warning);
        gameAttention.IsClosable(false);
        gameAttention.CornerRadius(CornerRadius{10, 10, 10, 10});
        StackPanel attentionBody;
        attentionBody.Spacing(8);
        attentionBody.Padding(Thickness{0, 0, 0, 12});
        gameAttentionMessage = label(L"", 14);
        attentionBody.Children().Append(gameAttentionMessage);
        StackPanel attentionActions;
        attentionActions.Orientation(Orientation::Horizontal);
        attentionActions.Spacing(8);
        gameAttentionSettings = button(appText("ui.settings"));
        gameAttentionSettings.Click([this](auto &&, auto &&) { showSettings(); });
        attentionActions.Children().Append(gameAttentionSettings);
        gameAttentionWorkspaceUpdate = button(appText("message.update_workspace"));
        gameAttentionWorkspaceUpdate.Click([this](auto &&, auto &&) { updateWorkspace(); });
        attentionActions.Children().Append(gameAttentionWorkspaceUpdate);
        if (!g.layout.empty()) {
            auto recheck = button(appText("ui.recheck"));
            recheck.Click([this](auto &&, auto &&) { showGame(); });
            attentionActions.Children().Append(recheck);
        }
        attentionBody.Children().Append(attentionActions);
        gameAttention.Content(attentionBody);
        content.Children().Append(gameAttention);
        const bool gameTesting = updateGameAttention(g, g.gameTesting, selectedError);
        if (!selectedError.empty() || g.layout.empty())
            return;
        const auto card = makeWorkshopCard(
            g, workshopScale, Resources(), appText, [this] { launch(); },
            [this] { openWorkshopEditor(); }, [this](int scale) { workshopScale = scale; });
        validationWarning = card.validationWarning;
        validation = card.validation;
        auto run = card.run;
        if (workshopEditor->editor)
            card.frame.Visibility(Visibility::Collapsed);
        content.Children().Append(card.frame);
        if (workshopEditor->editor) {
            auto editor = retro_canvas::windows::workshop::makeEditorView(
                *workshopEditor->editor, appText,
                [this] {
                    if (workshopEditor->discardEditorDraft()) {
                        workshopEditor->clearEditorPreview();
                        workshopEditor->editor.reset();
                        showGame();
                    }
                },
                [this] { launch(); }, [this] { workshopEditor->saveEditorLayout(); },
                [this](auto tab) {
                    if (workshopEditor->editor) {
                        workshopEditor->editor->tab = tab;
                        workshopEditor->updateEditorSelection();
                        if (tab == companion::workshop::editor::ItemList::images)
                            workshopEditor->refreshEditorImages(true);
                    }
                },
                [this](auto list, auto source) {
                    if (workshopEditor->editor) {
                        workshopEditor->editor->selections[static_cast<size_t>(list)] = source;
                        workshopEditor->updateEditorSelection();
                    }
                },
                [this](auto source, int x, int y) {
                    return workshopEditor->changeEditorPosition(source, x, y);
                },
                [this](auto source, const std::string &value) {
                    return workshopEditor->changeEditorText(source, value);
                },
                [this](const std::string &name) { workshopEditor->addEditorComponent(name); },
                [this](auto source) { workshopEditor->removeEditorItem(source); },
                [this](auto source, std::size_t destination) {
                    workshopEditor->moveEditorItem(source, destination);
                },
                [this](const std::string &value) {
                    workshopEditor->addEditorEntry(companion::workshop::editor::ItemList::texts,
                                                   value);
                },
                [this](const std::string &value) {
                    workshopEditor->addEditorEntry(companion::workshop::editor::ItemList::images,
                                                   value);
                },
                [this] { workshopEditor->refreshEditorImages(true); },
                [this](auto source, const std::string &value) {
                    return workshopEditor->changeEditorImage(source, value);
                });
            ScrollViewer actionScroll;
            actionScroll.HorizontalContentAlignment(HorizontalAlignment::Stretch);
            actionScroll.HorizontalScrollMode(ScrollMode::Auto);
            actionScroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Auto);
            actionScroll.VerticalScrollMode(ScrollMode::Disabled);
            actionScroll.VerticalScrollBarVisibility(ScrollBarVisibility::Disabled);
            actionScroll.Content(editor.actions);
            editorActions.Content(actionScroll);
            workshopEditor->bindView(editor);
            content.Children().Append(editor.frame);
        }
        StackPanel monitorRow;
        monitorRow.Spacing(8);
        monitorStatus = label(L"", 13);
        monitorStatus.Visibility(Visibility::Collapsed);
        monitorRow.Children().Append(monitorStatus);
        retryValidation = button(appText("windows.main.retry_validation"));
        retryValidation.Visibility(Visibility::Collapsed);
        retryValidation.Click([this](auto &&, auto &&) { validate(); });
        monitorRow.Children().Append(retryValidation);
        content.Children().Append(monitorRow);
        content.Children().Append(label(appText("ui.game_tools"), 20));
        const auto tools = makeGameTools(
            gameTesting, Resources(), appText,
            [this] {
                try {
                    const auto current = readSelectedCatalog();
                    if (current.layout != games[selected].layout)
                        throw LocalizedError(
                            "windows.errors.the_indexed_layout_changed_refresh_games_to_continue");
                    showGameFilesDialog(current, appText);
                } catch (const std::exception &e) {
                    status.Text(displayError(e));
                }
            },
            [this] {
                try {
                    if (!currentGamePreference())
                        showGamePreferences();
                    else
                        launchGame();
                } catch (const std::exception &e) {
                    status.Text(displayError(e));
                }
            },
            [this] { showCapture(); }, [this, game = g] { showSessions(game); },
            [this] { showGamePreferences(); });
        auto gameTile = tools.game;
        gameTileSummary = tools.gameSummary;
        content.Children().Append(tools.grid);
        Expander developerTools;
        developerTools.Header(box_value(appText("ui.developer_tools")));
        auto validateAll = button(appText("ui.validate_all_layouts"));
        validateAll.HorizontalAlignment(HorizontalAlignment::Left);
        validateAll.Click([this](auto &&, auto &&) { validateAllLayouts(); });
        auto deployButton = button(appText("ui.deploy_to_console"));
        deployButton.HorizontalAlignment(HorizontalAlignment::Left);
        deployButton.Click([this](auto &&, auto &&) { showDeploy(); });
        Grid developerActions;
        developerActions.ColumnSpacing(8);
        developerActions.RowSpacing(8);
        ColumnDefinition validateColumn, deployColumn;
        validateColumn.Width(GridLengthHelper::Auto());
        deployColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        developerActions.ColumnDefinitions().Append(validateColumn);
        developerActions.ColumnDefinitions().Append(deployColumn);
        developerActions.RowDefinitions().Append(RowDefinition());
        developerActions.RowDefinitions().Append(RowDefinition());
        developerActions.Children().Append(validateAll);
        Grid::SetColumn(deployButton, 1);
        developerActions.Children().Append(deployButton);
        auto weakDeploy = make_weak(deployButton);
        developerActions.SizeChanged([weakDeploy](auto &&, SizeChangedEventArgs const &args) {
            if (auto deploy = weakDeploy.get()) {
                bool compact = args.NewSize().Width < 390;
                Grid::SetColumn(deploy, compact ? 0 : 1);
                Grid::SetRow(deploy, compact ? 1 : 0);
            }
        });
        developerTools.HorizontalAlignment(HorizontalAlignment::Stretch);
        developerTools.HorizontalContentAlignment(HorizontalAlignment::Stretch);
        developerTools.Content(developerActions);
        content.Children().Append(developerTools);
        status = label(!startupWarning.empty()
                           ? startupWarning
                           : (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT
                                  ? formatLocalized(appText("windows.game_test.running"),
                                                    {{L"game", gameSessionTitle}})
                                  : (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT
                                         ? formatLocalized(appText("windows.workshop.running"),
                                                           {{L"game", workshopTitle}})
                                         : appText("windows.main.development_preview"))),
                       13);
        content.Children().Append(status);
        refreshGamePreferences();
        auto weak = get_weak();
        auto dispatcher = window.DispatcherQueue();
        auto currentWatcher = watcherGeneration;
        watcher = std::make_unique<WorkspaceWatch>(
            root, g.layout.parent_path(),
            [weak, dispatcher, currentWatcher, run, gameTile](bool ok) {
                dispatcher.TryEnqueue([weak, currentWatcher, ok, run, gameTile] {
                    if (auto self = weak.get(); self && self->watcherGeneration == currentWatcher) {
                        if (ok) {
                            try {
                                const auto item = self->readSelectedCatalog();
                                const bool sameLayout =
                                    item.layout == self->games[self->selected].layout;
                                run.IsEnabled(sameLayout && item.workshopReady);
                                const auto error = sameLayout ? std::wstring{}
                                                              : appText("catalog.refresh_required");
                                gameTile.IsEnabled(
                                    self->updateGameAttention(item, item.gameTesting, error));
                                if (sameLayout)
                                    self->validate();
                                else {
                                    ++self->validationGeneration;
                                    self->validationWarning.Visibility(Visibility::Collapsed);
                                }
                            } catch (const std::exception &e) {
                                run.IsEnabled(false);
                                gameTile.IsEnabled(false);
                                ++self->validationGeneration;
                                self->validationWarning.Visibility(Visibility::Collapsed);
                                self->updateGameAttention(self->games[self->selected], false,
                                                          displayError(e));
                            }
                        } else {
                            self->monitorStatus.Text(appText("windows.main.automatic_monitoring_is_"
                                                             "unavailable_retry_validation_af"));
                            self->monitorStatus.Visibility(Visibility::Visible);
                            self->retryValidation.Visibility(Visibility::Visible);
                        }
                    }
                });
            });
        if (!watcher->available()) {
            monitorStatus.Text(
                appText("windows.main.automatic_monitoring_is_unavailable_retry_validation_af"));
            monitorStatus.Visibility(Visibility::Visible);
            retryValidation.Visibility(Visibility::Visible);
        }
        validate();
    }

    fire_and_forget showGamePreferences() {
        try {
            ContentDialog dialog;
            dialog.XamlRoot(window.Content().XamlRoot());
            dialog.Title(box_value(appText("windows.game_preferences.settings")));
            const auto preferences = makeGamePreferenceControls(
                appText, [this] { chooseRom(); }, [this] { chooseSave(); }, [this] { clearSave(); },
                [this](int scale) { changeGameScale(scale); });
            preferenceSummary = preferences.summary;
            chooseSaveButton = preferences.chooseSave;
            clearSaveButton = preferences.clearSave;
            gameScale = preferences.scale;
            refreshGamePreferences();
            dialog.Content(preferences.panel);
            dialog.CloseButtonText(appText("ui.close"));
            co_await dialog.ShowAsync();
        } catch (const winrt::hresult_error &error) {
            OutputDebugStringW(error.message().c_str());
        }
        preferenceSummary = nullptr;
        chooseSaveButton = nullptr;
        clearSaveButton = nullptr;
        gameScale = nullptr;
        refreshGamePreferences();
    }

    fire_and_forget showAbout() {
        try {
            ContentDialog dialog;
            dialog.XamlRoot(window.Content().XamlRoot());
            dialog.Title(box_value(appText("about.title")));
            StackPanel panel;
            panel.Spacing(8);
            panel.Children().Append(
                label(appText("about.version") + L": " + RETRO_CANVAS_VERSION, 14));
            panel.Children().Append(label(appText("about.build") + L": " + RETRO_CANVAS_BUILD, 14));
            panel.Children().Append(label(appText("about.credit"), 14));
            HyperlinkButton project;
            project.Content(box_value(appText("about.project")));
            project.NavigateUri(
                Windows::Foundation::Uri(L"https://github.com/lincolnpomper/retro-canvas"));
            panel.Children().Append(project);
            HyperlinkButton license;
            license.Content(box_value(appText("about.license")));
            license.NavigateUri(Windows::Foundation::Uri(
                L"https://github.com/lincolnpomper/retro-canvas/blob/main/LICENSE.md"));
            panel.Children().Append(license);
            dialog.Content(panel);
            dialog.CloseButtonText(appText("ui.close"));
            co_await dialog.ShowAsync();
        } catch (const winrt::hresult_error &error) {
            OutputDebugStringW(error.message().c_str());
            OutputDebugStringW(L"\n");
        }
    }

    fire_and_forget showAllValidationResult(std::wstring message) {
        try {
            ContentDialog dialog;
            dialog.XamlRoot(window.Content().XamlRoot());
            dialog.Title(box_value(appText("ui.validate_all_layouts")));
            auto body = label(message);
            body.IsTextSelectionEnabled(true);
            ScrollViewer scroll;
            scroll.MaxHeight(420);
            scroll.Content(body);
            dialog.Content(scroll);
            dialog.CloseButtonText(appText("ui.close"));
            co_await dialog.ShowAsync();
        } catch (const winrt::hresult_error &error) {
            OutputDebugStringW(error.message().c_str());
        }
    }

    void validateAllLayouts() {
        if (validatingAllLayouts || root.empty())
            return;
        validatingAllLayouts = true;
        if (status)
            status.Text(appText("windows.validation.all_running"));
        auto weak = get_weak();
        auto dispatcher = window.DispatcherQueue();
        auto cli = cliPath(), workspace = root;
        std::thread([weak, dispatcher, cli, workspace] {
            auto result = runAllLayoutValidation(cli, workspace, quoteArg);
            dispatcher.TryEnqueue([weak, workspace, result = std::move(result)] {
                if (auto self = weak.get()) {
                    self->validatingAllLayouts = false;
                    const bool hasReport = result.output.rfind("PASS ", 0) == 0 ||
                                           result.output.rfind("FAIL ", 0) == 0 ||
                                           result.output.rfind("ERROR ", 0) == 0;
                    auto message =
                        appText(!result.started || result.exitCode > 2 || !hasReport
                                    ? "windows.validation.all_unavailable"
                                    : (result.exitCode == 0 ? "windows.validation.all_success"
                                                            : "windows.validation.all_issues"));
                    message += L"\n" + workspace.wstring();
                    if (!result.output.empty()) {
                        try {
                            auto details = wide(filterAllLayoutValidationOutput(result.output));
                            auto prefix = workspace.wstring() + L"\\";
                            for (size_t at = 0;
                                 (at = details.find(prefix, at)) != std::wstring::npos;)
                                details.erase(at, prefix.size());
                            message += L"\n\n" + details;
                        } catch (...) {
                            OutputDebugStringW(L"Unable to decode layout validation output.\n");
                        }
                    }
                    if (self->status)
                        self->status.Text(appText(
                            !result.started || result.exitCode > 2 || !hasReport
                                ? "windows.validation.all_unavailable"
                                : (result.exitCode == 0 ? "windows.validation.all_success"
                                                        : "windows.validation.all_issues")));
                    self->showAllValidationResult(message);
                }
            });
        }).detach();
    }

    fire_and_forget showDeploy() {
        auto weak = get_weak();
        try {
            if (games.empty())
                co_return;
            if (deployingConsole) {
                if (status)
                    status.Text(appText("windows.deploy.busy"));
                co_return;
            }
            auto game = games[selected];
            const auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
            auto host = wide(settings.at("console_host").get<std::string>());
            const auto binaries = packaged ? toolRoot / L"console" : toolRoot / L"build/rocknix";
            const auto renderer = binaries / L"retro-canvas",
                       launcher = binaries / L"retro-canvas-console-launcher",
                       installer = binaries / L"retro-canvas-console-installer";
            const bool available = fs::is_regular_file(renderer) && fs::is_regular_file(launcher) &&
                                   fs::is_regular_file(installer) && fs::is_regular_file(cliPath());
            auto prefFile = envPath(L"APPDATA") / L"Retro Canvas/console-deploy-settings.json";
            nlohmann::json preferences = nlohmann::json::object();
            if (fs::exists(prefFile)) {
                std::ifstream input(prefFile);
                preferences = nlohmann::json::parse(input);
                if (!preferences.is_object())
                    throw std::runtime_error("Invalid console deployment settings.");
            }
            if (preferences.contains("_last_host") && preferences["_last_host"].is_string())
                host = wide(preferences["_last_host"].get<std::string>());
            const auto hostKey = to_string(hstring(host)), gameKey = to_string(game.id);
            std::wstring previousRom, previousSave;
            if (preferences.contains(hostKey) && preferences[hostKey].contains(gameKey)) {
                const auto &saved = preferences[hostKey][gameKey];
                previousRom = wide(saved.at("rom").get<std::string>());
                previousSave = wide(saved.at("save").get<std::string>());
            }
            ContentDialog dialog;
            dialog.XamlRoot(window.Content().XamlRoot());
            dialog.Title(box_value(appText("ui.deploy_to_console_2")));
            StackPanel panel;
            panel.Spacing(10);
            panel.Children().Append(
                label(appText("ui.deploys_a_separate_test_port_for_the_selected_game_the_rom_m")));
            if (!available)
                panel.Children().Append(label(appText("windows.deploy.binaries_missing")));
            ComboBox consoleInput;
            consoleInput.Header(box_value(appText("settings.consoles")));
            const auto consoles = settings.at("consoles");
            int selectedConsole = -1;
            for (size_t index = 0; index < consoles.size(); ++index) {
                const auto &console = consoles[index];
                const auto label = console.at("name").get<std::string>() + " (" +
                                   console.at("host").get<std::string>() + ")";
                consoleInput.Items().Append(box_value(to_hstring(label)));
                if (wide(console.at("host").get<std::string>()) == host)
                    selectedConsole = static_cast<int>(index);
            }
            if (selectedConsole < 0 && !consoles.empty())
                selectedConsole = 0;
            consoleInput.SelectedIndex(selectedConsole);
            panel.Children().Append(consoleInput);
            TextBox romInput;
            romInput.Header(box_value(appText("ui.rom_path_on_console")));
            romInput.Text(previousRom);
            panel.Children().Append(romInput);
            TextBox saveInput;
            saveInput.Header(box_value(appText("ui.save_path_on_console_optional")));
            saveInput.Text(previousSave);
            panel.Children().Append(saveInput);
            auto weakConsoleInput = make_weak(consoleInput);
            consoleInput.SelectionChanged([consoles, preferences, gameKey, romInput, saveInput,
                                           weakConsoleInput](auto &&, auto &&) {
                auto control = weakConsoleInput.get();
                if (!control)
                    return;
                auto index = control.SelectedIndex();
                if (index < 0 || static_cast<size_t>(index) >= consoles.size())
                    return;
                auto key = consoles[index].at("host").get<std::string>();
                std::string rom, save;
                if (preferences.contains(key) && preferences[key].contains(gameKey)) {
                    rom = preferences[key][gameKey].value("rom", std::string());
                    save = preferences[key][gameKey].value("save", std::string());
                }
                romInput.Text(to_hstring(rom));
                saveInput.Text(to_hstring(save));
            });
            if (selectedConsole >= 0 &&
                wide(consoles[selectedConsole].at("host").get<std::string>()) != host) {
                romInput.Text(L"");
                saveInput.Text(L"");
            }
            dialog.Content(panel);
            dialog.PrimaryButtonText(appText("ui.deploy"));
            dialog.CloseButtonText(appText("ui.cancel"));
            dialog.IsPrimaryButtonEnabled(available && selectedConsole >= 0);
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary)
                co_return;
            auto self = weak.get();
            if (!self)
                co_return;
            const auto consoleIndex = consoleInput.SelectedIndex();
            if (consoleIndex < 0 || static_cast<size_t>(consoleIndex) >= consoles.size())
                throw std::runtime_error("Select a console.");
            auto hostValue = wide(consoles[consoleIndex].at("host").get<std::string>()),
                 deviceValue = wide(consoles[consoleIndex].at("model").get<std::string>()),
                 romValue = std::wstring(romInput.Text()),
                 saveValue = std::wstring(saveInput.Text());
            if (hostValue.empty() || romValue.empty())
                throw std::runtime_error("Console host and ROM path are required.");
            preferences[to_string(hstring(hostValue))][gameKey] = {
                {"rom", to_string(hstring(romValue))}, {"save", to_string(hstring(saveValue))}};
            preferences["_last_host"] = to_string(hstring(hostValue));
            fs::create_directories(prefFile.parent_path());
            auto temp = prefFile;
            temp += L".tmp-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                    std::to_wstring(GetTickCount64());
            {
                std::ofstream output(temp, std::ios::binary);
                output << preferences.dump(2) << '\n';
                if (!output)
                    throw std::runtime_error("Cannot save console deployment settings.");
            }
            if (!MoveFileExW(temp.c_str(), prefFile.c_str(),
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                DeleteFileW(temp.c_str());
                throw std::runtime_error("Cannot save console deployment settings.");
            }
            auto cli = self->cliPath(), workspace = self->root;
            auto dispatcher = self->window.DispatcherQueue();
            self->deployingConsole = true;
            if (self->status)
                self->status.Text(appText("windows.deploy.running"));
            std::thread([weak, dispatcher, cli, workspace, game, hostValue, deviceValue, romValue,
                         saveValue, renderer, launcher, installer] {
                auto command = quoteArg(cli.wstring()) + L" --workspace " +
                               quoteArg(workspace.wstring()) + L" console-deploy --host " +
                               quoteArg(hostValue) + L" --device " + quoteArg(deviceValue) +
                               L" --game " + quoteArg(game.id) + L" --rom " + quoteArg(romValue) +
                               L" --renderer " + quoteArg(renderer.wstring()) + L" --launcher " +
                               quoteArg(launcher.wstring()) + L" --installer " +
                               quoteArg(installer.wstring());
                if (!saveValue.empty())
                    command += L" --save " + quoteArg(saveValue);
                STARTUPINFOW si{};
                si.cb = sizeof(si);
                PROCESS_INFORMATION pi{};
                DWORD code = 1;
                SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
                HANDLE reader = nullptr, writer = nullptr;
                std::string output;
                if (CreatePipe(&reader, &writer, &security, 0)) {
                    SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
                    si.dwFlags = STARTF_USESTDHANDLES;
                    si.hStdOutput = writer;
                    si.hStdError = writer;
                    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
                    const bool started = CreateProcessW(cli.c_str(), command.data(), nullptr,
                                                        nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                                        workspace.c_str(), &si, &pi) != FALSE;
                    CloseHandle(writer);
                    if (started) {
                        CloseHandle(pi.hThread);
                        char buffer[4096];
                        DWORD count = 0;
                        while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count)
                            if (output.size() < 65536)
                                output.append(buffer, count);
                        WaitForSingleObject(pi.hProcess, INFINITE);
                        GetExitCodeProcess(pi.hProcess, &code);
                        CloseHandle(pi.hProcess);
                    }
                    CloseHandle(reader);
                }
                dispatcher.TryEnqueue([weak, code, output] {
                    if (auto app = weak.get()) {
                        app->deployingConsole = false;
                        auto message =
                            appText(code == 0 ? "windows.deploy.success" : "windows.deploy.failed");
                        if (code != 0 && !output.empty()) {
                            try {
                                message += L"\n\n" + wide(output);
                            } catch (...) {
                            }
                        }
                        if (app->status)
                            app->status.Text(message);
                        MessageBoxW(GetActiveWindow(), message.c_str(),
                                    appText("ui.deploy_to_console_2").c_str(),
                                    MB_OK | (code == 0 ? MB_ICONINFORMATION : MB_ICONERROR));
                    }
                });
            }).detach();
        } catch (const std::exception &e) {
            auto message = displayError(e);
            MessageBoxW(GetActiveWindow(), message.c_str(),
                        appText("ui.deploy_to_console_2").c_str(), MB_OK | MB_ICONERROR);
        } catch (const winrt::hresult_error &error) {
            OutputDebugStringW(error.message().c_str());
        }
    }

    fire_and_forget showCapture() {
        auto weak = get_weak();
        try {
            if (capturingConsole) {
                if (status)
                    status.Text(appText("windows.capture.busy"));
                co_return;
            }
            const bool active = !gameSessionPath.empty() && gameSession &&
                                WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT;
            ContentDialog dialog;
            dialog.XamlRoot(window.Content().XamlRoot());
            dialog.Title(box_value(appText("windows.capture.choose_title")));
            StackPanel content;
            content.Spacing(10);
            content.Children().Append(label(appText(active ? "windows.capture.choose_description"
                                                           : "windows.capture.local_unavailable")));
            auto captureSettings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
            auto consoles = captureSettings.at("consoles");
            ComboBox consoleInput;
            consoleInput.Header(box_value(appText("settings.consoles")));
            int chosen = -1;
            for (size_t i = 0; i < consoles.size(); ++i) {
                const auto &console = consoles[i];
                consoleInput.Items().Append(
                    box_value(to_hstring(console.at("name").get<std::string>() + " (" +
                                         console.at("host").get<std::string>() + ")")));
                if (console.at("host") == captureSettings.at("console_host"))
                    chosen = static_cast<int>(i);
            }
            if (chosen < 0 && !consoles.empty())
                chosen = 0;
            consoleInput.SelectedIndex(chosen);
            content.Children().Append(consoleInput);
            dialog.Content(content);
            dialog.PrimaryButtonText(appText("windows.capture.local_button"));
            dialog.IsPrimaryButtonEnabled(active);
            dialog.SecondaryButtonText(appText("windows.capture.console_button"));
            dialog.IsSecondaryButtonEnabled(chosen >= 0);
            dialog.CloseButtonText(appText("ui.cancel"));
            const auto selection = co_await dialog.ShowAsync();
            if (auto self = weak.get()) {
                if (selection == ContentDialogResult::Primary)
                    self->captureScreens(true);
                else if (selection == ContentDialogResult::Secondary) {
                    auto index = consoleInput.SelectedIndex();
                    if (index >= 0 && static_cast<size_t>(index) < consoles.size())
                        self->captureScreens(false,
                                             wide(consoles[index].at("host").get<std::string>()));
                }
            }
        } catch (const std::exception &error) {
            auto message = displayError(error);
            MessageBoxW(GetActiveWindow(), message.c_str(),
                        appText("windows.capture.choose_title").c_str(), MB_OK | MB_ICONERROR);
        } catch (const winrt::hresult_error &error) {
            OutputDebugStringW(error.message().c_str());
            OutputDebugStringW(L"\n");
        }
    }

    static fire_and_forget loadCapturePreview(Image image, fs::path path) {
        auto weak = make_weak(image);
        try {
            auto file =
                co_await Windows::Storage::StorageFile::GetFileFromPathAsync(path.wstring());
            auto stream = co_await file.OpenReadAsync();
            Microsoft::UI::Xaml::Media::Imaging::BitmapImage bitmap;
            co_await bitmap.SetSourceAsync(stream);
            if (auto target = weak.get())
                target.Source(bitmap);
        } catch (const winrt::hresult_error &error) {
            OutputDebugStringW(error.message().c_str());
            OutputDebugStringW(L"\n");
        }
    }

    void showCaptureResult(const ConsoleCaptureResult &result) {
        ContentDialog dialog;
        dialog.XamlRoot(window.Content().XamlRoot());
        dialog.Title(box_value(appText("ui.screens_captured")));
        StackPanel contentPanel;
        contentPanel.Spacing(12);
        contentPanel.Children().Append(label(result.folder.wstring(), 12));
        Grid images;
        images.ColumnSpacing(12);
        ColumnDefinition left, right;
        left.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        right.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        images.ColumnDefinitions().Append(left);
        images.ColumnDefinitions().Append(right);
        auto addImage = [&](const fs::path &path, const char *heading, int column) {
            StackPanel tile;
            tile.Spacing(8);
            tile.Children().Append(label(appText(heading), 14));
            Image image;
            image.MaxHeight(240);
            image.Stretch(Stretch::Uniform);
            tile.Children().Append(image);
            loadCapturePreview(image, path);
            auto open = button(appText("ui.open_image"));
            open.Click([path](auto &&, auto &&) {
                ShellExecuteW(GetActiveWindow(), L"open", path.c_str(), nullptr, nullptr,
                              SW_SHOWNORMAL);
            });
            tile.Children().Append(open);
            Grid::SetColumn(tile, column);
            images.Children().Append(tile);
        };
        addImage(result.top, "ui.top_screen", 0);
        addImage(result.bottom, "ui.bottom_screen", 1);
        contentPanel.Children().Append(images);
        dialog.Content(contentPanel);
        dialog.PrimaryButtonText(appText("windows.capture.open_folder"));
        dialog.CloseButtonText(appText("ui.close"));
        const auto folder = result.folder;
        dialog.PrimaryButtonClick([folder](auto const &, auto const &) {
            ShellExecuteW(GetActiveWindow(), L"open", folder.c_str(), nullptr, nullptr,
                          SW_SHOWNORMAL);
        });
        dialog.ShowAsync();
    }

    void captureScreens(bool local, std::wstring consoleHost = {}) {
        if (capturingConsole) {
            if (status)
                status.Text(appText("windows.capture.busy"));
            return;
        }
        if (local && (gameSessionPath.empty() || !gameSession ||
                      WaitForSingleObject(gameSession, 0) != WAIT_TIMEOUT)) {
            if (status)
                status.Text(appText("windows.capture.local_unavailable"));
            return;
        }
        const auto cli = cliPath(), workspace = root;
        if (!fs::is_regular_file(cli)) {
            if (status)
                status.Text(appText("windows.main.console_capture_requires_the_retro_canvas_cli"));
            return;
        }
        const auto session = local ? gameSessionPath : fs::path{};
        capturingConsole = true;
        if (status)
            status.Text(appText(local ? "windows.capture.local_running"
                                      : "windows.main.capturing_both_console_screens"));
        auto weak = get_weak();
        auto dispatcher = window.DispatcherQueue();
        std::thread([weak, dispatcher, cli, workspace, session, local, consoleHost] {
            const auto result =
                local ? captureLocalScreens(cli, workspace, session, quoteArg, appText, wide)
                      : captureConsoleScreens(cli, workspace, quoteArg, appText, wide, consoleHost);
            if (!dispatcher.TryEnqueue([weak, result, local] {
                    if (auto self = weak.get()) {
                        self->capturingConsole = false;
                        if (self->status)
                            self->status.Text(
                                appText(result.folder.empty()
                                            ? (local ? "windows.capture.local_failed"
                                                     : "windows.main.console_capture_failed")
                                            : (local ? "windows.capture.local_saved"
                                                     : "windows.main.console_screenshots_saved")));
                        if (result.folder.empty())
                            MessageBoxW(GetActiveWindow(), result.message.c_str(),
                                        appText(local ? "windows.capture.local_title"
                                                      : "windows.capture.title")
                                            .c_str(),
                                        MB_OK | MB_ICONERROR);
                        else
                            self->showCaptureResult(result);
                    }
                }))
                OutputDebugStringW(L"Could not dispatch capture result.\n");
        }).detach();
    }

    void showSessions(const Game &game) {
        try {
            auto weak = get_weak();
            showGameSessions(
                window, settingsFile(), envPath(L"USERPROFILE"), game.id, game.title,
                [weak] {
                    auto self = weak.get();
                    return !self || (self->gameSession &&
                                     WaitForSingleObject(self->gameSession, 0) != WAIT_OBJECT_0);
                },
                [weak](const char *key) {
                    if (auto self = weak.get())
                        return self->text(key, wide(key).c_str());
                    return wide(key);
                });
        } catch (const std::exception &e) {
            auto message = formatLocalized(appText("windows.sessions.list_failed"),
                                           {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(),
                        MB_OK | MB_ICONERROR);
        }
    }

    void showSettings() {
        if (workshopEditor->editor)
            return;
        try {
            auto weak = get_weak();
            showAppSettings(
                window, settingsFile(), envPath(L"USERPROFILE"), [this] { return root; },
                [this](const fs::path &workspace, const fs::path &current) {
                    workspaceActions().prepareForSettings(workspace, current);
                },
                [this](fs::path workspace) {
                    const bool changed = root != workspace;
                    startupWarning.clear();
                    if (changed) {
                        root = std::move(workspace);
                        load();
                        showGames();
                        showGame();
                    } else
                        showGame();
                },
                [this] { updateWorkspace(); },
                [weak](const char *key) {
                    if (auto self = weak.get())
                        return self->text(key, wide(key).c_str());
                    return wide(key);
                });
        } catch (const std::exception &e) {
            auto message = formatLocalized(appText("windows.settings.open_failed"),
                                           {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(),
                        MB_OK | MB_ICONERROR);
        }
    }

    void updateWorkspace() {
        const bool hadDraft = workshopEditor->editor && workshopEditor->editor->dirty;
        if (!workshopEditor->discardEditorDraft())
            return;
        if (hadDraft)
            showGame();
        bool updated = false;
        try {
            updated = workspaceActions().updateManually(root);
        } catch (const std::exception &e) {
            if (status)
                status.Text(displayError(e));
            return;
        }
        if (!updated)
            return;
        try {
            refreshGames();
            if (!catalogError.empty()) {
                MessageBoxW(GetActiveWindow(), catalogError.c_str(),
                            appText("windows.workspace.update_title").c_str(),
                            MB_OK | MB_ICONWARNING);
                return;
            }
            MessageBoxW(GetActiveWindow(), appText("workspace.update_complete").c_str(),
                        appText("windows.workspace.update_title").c_str(),
                        MB_OK | MB_ICONINFORMATION);
        } catch (const std::exception &e) {
            const auto message = displayError(e);
            MessageBoxW(GetActiveWindow(), message.c_str(),
                        appText("windows.workspace.update_title").c_str(), MB_OK | MB_ICONERROR);
        }
    }

    bool updateGameAttention(const Game &game, bool canTest, const std::wstring &catalogIssue) {
        const auto attention = buildGameAttention(
            game, canTest, catalogIssue, appText,
            [](const std::string &key) { return catalog.contains(key); }, wide,
            [this, &game] {
                const auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
                const auto cli = cliPath();
                const RuntimePaths paths{
                    cli,
                    cli.parent_path() / L"retro-canvas.exe",
                    fs::u8path(settings.at("retroarch").get<std::string>()),
                    fs::u8path(settings.at("retroarch_cores").get<std::string>()),
                    game.layout.parent_path() / L"profile.json",
                    fs::u8path(settings.at("test_sessions").get<std::string>())};
                return checkGameRuntime(paths);
            },
            [this](const RuntimeIssue &issue) { return runtimeMessage(issue); }, displayError);
        gameAttentionMessage.Text(attention.message);
        gameAttentionSettings.Visibility(attention.showSettings ? Visibility::Visible
                                                                : Visibility::Collapsed);
        gameAttentionWorkspaceUpdate.Visibility(
            attention.showWorkspaceUpdate ? Visibility::Visible : Visibility::Collapsed);
        gameAttention.IsOpen(!attention.message.empty());
        return attention.ready;
    }

    void updateSidebarLock() {
        const bool enabled = !workshopEditor->editor;
        if (sidebarRefresh)
            sidebarRefresh.IsEnabled(enabled && !root.empty());
        if (filter)
            filter.IsEnabled(enabled);
        if (!navigation)
            return;
        for (const auto &entry : navigation.MenuItems()) {
            if (auto item = entry.try_as<NavigationViewItem>())
                item.IsEnabled(enabled);
        }
        for (const auto &entry : navigation.FooterMenuItems()) {
            if (auto item = entry.try_as<NavigationViewItem>())
                item.IsEnabled(enabled);
        }
    }

    void showGames() {
        updatingNavigation = true;
        populateGameNavigation(navigation, games, selected, filter.SelectedIndex(), Resources(),
                               appText);
        updateSidebarLock();
        updatingNavigation = false;
    }

    void OnLaunched(LaunchActivatedEventArgs const &) {
        Resources().MergedDictionaries().Append(
            Microsoft::UI::Xaml::Controls::XamlControlsResources{});
        const auto appDirectory = executableDirectory();
        packaged = fs::is_regular_file(appDirectory / L"retro-canvas-package.json") &&
                   fs::is_regular_file(appDirectory / L"bin/retro-canvas-cli.exe");
        toolRoot = packaged ? appDirectory : WorkspaceActions::findDevelopmentWorkspace();
        root = packaged ? fs::path{} : toolRoot;
        auto workspace = workspaceActions().initialize(
            root, [] { return settingsFile(); }, [] { return envPath(L"USERPROFILE"); });
        root = std::move(workspace.root);
        startupWarning = std::move(workspace.warning);
        // Development-only runtime path for the locally built UCRT CLI; no system PATH is changed.
        const fs::path runtime = L"C:/msys64/ucrt64/bin";
        if (!packaged && !toolRoot.empty() && fs::exists(cliPath()) && fs::is_directory(runtime)) {
            DWORD size = GetEnvironmentVariableW(L"PATH", nullptr, 0);
            std::wstring oldPath(size, L'\0');
            if (size && GetEnvironmentVariableW(L"PATH", oldPath.data(), size)) {
                oldPath.resize(wcslen(oldPath.c_str()));
                auto value = runtime.wstring() + L";" + oldPath;
                SetEnvironmentVariableW(L"PATH", value.c_str());
            }
        }
        if (!toolRoot.empty()) {
            if (!root.empty())
                load();
        }
        window = Window();
        window.Title(appText("windows.main.retro_canvas_command_center_development_preview"));
        auto editorOwner = get_weak();
        workshopEditor = std::make_shared<retro_canvas::windows::workshop::EditorController>(
            window.DispatcherQueue(), appText, displayError,
            [editorOwner] {
                if (auto self = editorOwner.get())
                    return self->cliPath();
                return fs::path{};
            },
            [editorOwner]() -> std::optional<Game> {
                if (auto self = editorOwner.get(); self && !self->games.empty())
                    return self->games[self->selected];
                return {};
            },
            [editorOwner] {
                if (auto self = editorOwner.get())
                    self->showGame();
            });
        // Match the reference window in effective pixels while fitting smaller displays.
        HWND hwnd{};
        check_hresult(window.as<IWindowNative>()->get_WindowHandle(&hwnd));
        const auto dpi = GetDpiForWindow(hwnd);
        auto appWindow = window.AppWindow();
        auto display = Microsoft::UI::Windowing::DisplayArea::GetFromWindowId(
            appWindow.Id(), Microsoft::UI::Windowing::DisplayAreaFallback::Nearest);
        auto workArea = display.WorkArea();
        appWindow.Resize({std::min(MulDiv(1055, dpi, 96), workArea.Width),
                          std::min(MulDiv(750, dpi, 96), workArea.Height)});
        navigation = NavigationView();
        navigation.PaneDisplayMode(NavigationViewPaneDisplayMode::Auto);
        navigation.OpenPaneLength(260);
        navigation.IsBackButtonVisible(NavigationViewBackButtonVisible::Collapsed);
        navigation.IsSettingsVisible(false);
        navigation.AlwaysShowHeader(false);
        Grid sidebarHeader;
        sidebarHeader.Margin(Thickness{4, 0, 4, 8});
        ColumnDefinition sidebarTitleColumn, sidebarRefreshColumn;
        sidebarTitleColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        sidebarRefreshColumn.Width(GridLengthHelper::Auto());
        sidebarHeader.ColumnDefinitions().Append(sidebarTitleColumn);
        sidebarHeader.ColumnDefinitions().Append(sidebarRefreshColumn);
        auto sidebarTitle = label(appText("ui.games"), 12);
        sidebarTitle.Margin(Thickness{12, 0, 0, 0});
        sidebarTitle.VerticalAlignment(VerticalAlignment::Center);
        sidebarTitle.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
        sidebarHeader.Children().Append(sidebarTitle);
        sidebarRefresh = Button();
        sidebarRefresh.Content(SymbolIcon(Symbol::Refresh));
        sidebarRefresh.Style(Resources().Lookup(box_value(L"SubtleButtonStyle")).as<Style>());
        sidebarRefresh.IsEnabled(!root.empty());
        sidebarRefresh.Click([this](auto &&, auto &&) { refreshGames(); });
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(sidebarRefresh,
                                                                       appText("ui.refresh_games"));
        ToolTipService::SetToolTip(sidebarRefresh, box_value(appText("ui.refresh_games")));
        Grid::SetColumn(sidebarRefresh, 1);
        sidebarHeader.Children().Append(sidebarRefresh);
        navigation.PaneHeader(sidebarHeader);
        filter = ComboBox();
        filter.Items().Append(box_value(appText("ui.all_systems")));
        filter.Items().Append(box_value(L"GBA"));
        filter.Items().Append(box_value(L"SNES"));
        filter.SelectedIndex(0);
        filter.MinWidth(160);
        filter.HorizontalAlignment(HorizontalAlignment::Left);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
            filter, appText("windows.main.filter_games_by_system"));
        filter.SelectionChanged([this](auto &&, auto &&) { showGames(); });
        auto updatePane = [this, sidebarTitle](bool open) {
            sidebarTitle.Visibility(open ? Visibility::Visible : Visibility::Collapsed);
            filter.Visibility(open ? Visibility::Visible : Visibility::Collapsed);
            for (auto const &entry : navigation.MenuItems()) {
                auto item = entry.try_as<NavigationViewItem>();
                auto name = item ? item.Content().try_as<TextBlock>() : nullptr;
                if (name)
                    name.Visibility(open ? Visibility::Visible : Visibility::Collapsed);
                if (item && item.InfoBadge())
                    item.InfoBadge().Visibility(open ? Visibility::Visible : Visibility::Collapsed);
            }
        };
        navigation.PaneOpened([updatePane](auto &&, auto &&) { updatePane(true); });
        navigation.PaneClosed([updatePane](auto &&, auto &&) { updatePane(false); });
        navigation.SelectionChanged(
            [this](NavigationView const &, NavigationViewSelectionChangedEventArgs const &args) {
                if (updatingNavigation)
                    return;
                auto item = args.SelectedItem().try_as<NavigationViewItem>();
                if (!item || !item.Tag())
                    return;
                auto index = unbox_value<uint32_t>(item.Tag());
                if (index < games.size() && selected != index) {
                    if (workshopEditor->editor) {
                        showGames();
                        return;
                    }
                    selected = index;
                    showGame();
                }
            });
        FontIcon systemsIcon;
        systemsIcon.Glyph(L"\uE71D");
        NavigationViewItem systems;
        systems.Icon(systemsIcon);
        systems.Content(filter);
        systems.SelectsOnInvoked(false);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
            systems, appText("windows.main.filter_games_by_system"));
        ToolTipService::SetToolTip(systems,
                                   box_value(appText("windows.main.filter_games_by_system")));
        navigation.FooterMenuItems().Append(systems);
        NavigationViewItem settings;
        settings.Content(box_value(appText("ui.settings_2")));
        settings.Icon(SymbolIcon(Symbol::Setting));
        settings.SelectsOnInvoked(false);
        navigation.FooterMenuItems().Append(settings);
        NavigationViewItem about;
        about.Content(box_value(appText("windows.about.menu")));
        about.Icon(SymbolIcon(Symbol::Help));
        about.SelectsOnInvoked(false);
        navigation.FooterMenuItems().Append(about);
        navigation.ItemInvoked(
            [this, settings, systems, about](NavigationView const &,
                                             NavigationViewItemInvokedEventArgs const &args) {
                if (args.InvokedItemContainer() == settings)
                    showSettings();
                else if (args.InvokedItemContainer() == about)
                    showAbout();
                else if (args.InvokedItemContainer() == systems && !navigation.IsPaneOpen())
                    navigation.IsPaneOpen(true);
            });
        auto pane = ScrollViewer();
        content = StackPanel();
        content.Padding(Thickness{32, 16, 32, 28});
        content.Spacing(16);
        pane.Content(content);
        navigation.Content(pane);
        Grid layout;
        RowDefinition titleRow, contentRow;
        titleRow.Height(GridLengthHelper::Auto());
        contentRow.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        layout.RowDefinitions().Append(titleRow);
        layout.RowDefinitions().Append(contentRow);
        Grid::SetRow(navigation, 1);
        layout.Children().Append(navigation);
        if (Microsoft::UI::Windowing::AppWindowTitleBar::IsCustomizationSupported()) {
            TitleBar title;
            title.Title(appText("windows.app_title"));
            title.IsPaneToggleButtonVisible(true);
            title.Height(48);
            title.PaneToggleRequested(
                [this](auto &&, auto &&) { navigation.IsPaneOpen(!navigation.IsPaneOpen()); });
            navigation.IsPaneToggleButtonVisible(false);
            layout.Children().Append(title);
            window.ExtendsContentIntoTitleBar(true);
            window.SystemBackdrop(MicaBackdrop());
            window.Content(layout);
            window.SetTitleBar(title);
            window.AppWindow().TitleBar().PreferredHeightOption(
                Microsoft::UI::Windowing::TitleBarHeightOption::Tall);
        } else {
            navigation.IsPaneToggleButtonVisible(true);
            window.Content(layout);
        }
        window.AppWindow().Closing([this](auto &&, auto const &args) {
            if (!workshopEditor->discardEditorDraft())
                args.Cancel(true);
        });
        showGames();
        showGame();
        window.Activate();
    }
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    try {
        init_apartment(apartment_type::single_threaded);
        const auto directory = App::executableDirectory();
        const bool packaged = fs::is_regular_file(directory / L"retro-canvas-package.json") &&
                              fs::is_regular_file(directory / L"bin/retro-canvas-cli.exe");
        try {
            loadLocalization(packaged ? directory : WorkspaceActions::findDevelopmentWorkspace());
        } catch (const std::exception &e) {
            OutputDebugStringA(e.what());
            MessageBoxW(nullptr,
                        L"The localization catalog could not be loaded. Reinstall the app or check "
                        L"the development workspace.",
                        L"Retro Canvas", MB_ICONERROR);
            return 1;
        }
        auto hr = initializeWindowsAppRuntime();
        if (FAILED(hr)) {
            const auto message = appText("windows.bootstrap.runtime_missing");
            const auto title = appText("windows.app_name");
            MessageBoxW(nullptr, message.c_str(), title.c_str(), MB_ICONERROR);
            return int(hr);
        }
        Application::Start([](auto &&) { make<App>(); });
        MddBootstrapShutdown();
    } catch (hresult_error const &e) {
        const auto title =
            catalog.is_object() ? appText("windows.app_name") : std::wstring(L"Retro Canvas");
        MessageBoxW(nullptr, e.message().c_str(), title.c_str(), MB_ICONERROR);
        return int(e.code());
    } catch (const std::exception &e) {
        OutputDebugStringA(e.what());
        const auto title =
            catalog.is_object() ? appText("windows.app_name") : std::wstring(L"Retro Canvas");
        const auto message =
            catalog.is_object() ? displayError(e) : std::wstring(L"Retro Canvas could not start.");
        MessageBoxW(nullptr, message.c_str(), title.c_str(), MB_ICONERROR);
        return 1;
    }
    return 0;
}
