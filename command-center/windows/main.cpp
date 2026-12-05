#define NOMINMAX
#include "localized_error.hpp"
#include <windows.h>
#include <appmodel.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <microsoft.ui.xaml.window.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <thread>
#include <utility>
#include "runtime_diagnostics.hpp"
#include "game_catalog.hpp"
#include "session_actions.hpp"
#include "workspace_watch.hpp"
#include "game_preferences.hpp"
#include "game_session_actions.hpp"
#include "layout_validation.hpp"
#include "app_settings.hpp"
#include "settings_actions.hpp"
#include "workspace_actions.hpp"
#include <nlohmann/json.hpp>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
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

std::wstring appText(const char* key) {
    const auto& strings = std::as_const(catalog);
    const auto item = strings.find(key);
    if (item != strings.end() && item->is_string()) return winrt::to_hstring(item->get<std::string>()).c_str();
    OutputDebugStringA("Missing localization key: ");
    OutputDebugStringA(key);
    OutputDebugStringA("\n");
    return winrt::to_hstring(key).c_str();
}

std::wstring displayError(const std::exception& error) {
    return localizedException(error, appText, [](const std::string& value) {
        return std::wstring(winrt::to_hstring(value).c_str());
    });
}

void loadLocalization(const fs::path& directory) {
    std::ifstream input(directory / L"command-center/localization/en.json");
    if (!input) throw LocalizedError("windows.errors.localization_catalog_is_unavailable");
    auto parsed = nlohmann::json::parse(input);
    if (!parsed.is_object()) throw LocalizedError("windows.errors.localization_catalog_is_invalid");
    catalog = std::move(parsed);
}
}

struct App : ApplicationT<App, Microsoft::UI::Xaml::Markup::IXamlMetadataProvider> {
    Microsoft::UI::Xaml::XamlTypeInfo::XamlControlsXamlMetaDataProvider metadata{};
    Microsoft::UI::Xaml::Markup::IXamlType GetXamlType(Windows::UI::Xaml::Interop::TypeName const& name) { return metadata.GetXamlType(name); }
    Microsoft::UI::Xaml::Markup::IXamlType GetXamlType(hstring const& name) { return metadata.GetXamlType(name); }
    com_array<Microsoft::UI::Xaml::Markup::XmlnsDefinition> GetXmlnsDefinitions() { return metadata.GetXmlnsDefinitions(); }

    Window window{nullptr}; NavigationView navigation{nullptr}; StackPanel content{nullptr}; TextBlock status{nullptr}, validation{nullptr}, monitorStatus{nullptr}, preferenceSummary{nullptr}; ComboBox filter{nullptr}, gameScale{nullptr}; Button chooseSaveButton{nullptr}, clearSaveButton{nullptr}, retryValidation{nullptr}; Expander validationWarning{nullptr};
    InfoBar gameAttention{nullptr};
    TextBlock gameAttentionMessage{nullptr};
    Button gameAttentionSettings{nullptr};
    std::vector<Game> games; size_t selected = 0; fs::path root, toolRoot; HANDLE workshop = nullptr, gameSession = nullptr;
    int workshopScale = 2; std::wstring workshopTitle, startupWarning, gameSessionTitle;
    uint64_t workshopGeneration = 0;
    uint64_t validationGeneration = 0;
    uint64_t watcherGeneration = 0;
    uint64_t gameSessionGeneration = 0;
    bool updatingNavigation = false; bool packaged = false; bool capturingConsole = false;
    std::unique_ptr<WorkspaceWatch> watcher;
    ~App() { if (workshop) CloseHandle(workshop); if (gameSession) CloseHandle(gameSession); }

    static TextBlock label(std::wstring const& value, double size = 14) {
        TextBlock t; t.Text(value); t.FontSize(size); t.TextWrapping(TextWrapping::Wrap); return t;
    }
    static Button button(std::wstring const& value) { Button b; b.Content(box_value(value)); return b; }
    static Border cardSurface() {
        // ThemeResource keeps the card legible when Windows changes theme or contrast.
        return Microsoft::UI::Xaml::Markup::XamlReader::Load(
            LR"(<Border xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" Background="{ThemeResource CardBackgroundFillColorDefaultBrush}" BorderBrush="{ThemeResource CardStrokeColorDefaultBrush}" BorderThickness="1" CornerRadius="8" />)").as<Border>();
    }
    static std::wstring wide(std::string const& s) { return to_hstring(s).c_str(); }
    static fs::path envPath(const wchar_t* name) {
        DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
        if (!size) throw LocalizedError("windows.errors.required_windows_environment_path_is_unavailable");
        std::wstring value(size, L'\0');
        if (!GetEnvironmentVariableW(name, value.data(), size)) throw LocalizedError("windows.errors.cannot_read_windows_environment_path");
        value.resize(wcslen(value.c_str())); return fs::path(value);
    }
    static fs::path settingsFile() { return envPath(L"APPDATA") / L"Retro Canvas/settings.json"; }
    static fs::path preferencesFile() { return envPath(L"APPDATA") / L"Retro Canvas/game-test-settings.json"; }
    static std::wstring quoteArg(const std::wstring& value) {
        std::wstring result = L"\""; size_t slashes = 0;
        for (auto ch : value) {
            if (ch == L'\\') { ++slashes; continue; }
            if (ch == L'\"') { result.append(slashes * 2 + 1, L'\\'); result += ch; }
            else { result.append(slashes, L'\\'); result += ch; }
            slashes = 0;
        }
        result.append(slashes * 2, L'\\'); return result + L'\"';
    }
    void chooseRom() {
        if (games.empty()) return;
        wchar_t filename[32768]{};
        OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = GetActiveWindow();
        const auto filter = appText("windows.file_filter.rom") + L'\0' + L"*.gba;*.sfc;*.smc" + L'\0' + appText("windows.file_filter.all") + L'\0' + L"*.*" + L'\0';
        const auto title = appText("windows.file_picker.rom");
        dialog.lpstrFilter = filter.c_str();
        dialog.lpstrFile = filename; dialog.nMaxFile = static_cast<DWORD>(std::size(filename));
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; dialog.lpstrTitle = title.c_str();
        if (!GetOpenFileNameW(&dialog)) return;
        const fs::path rom = filename, workspace = root, cli = cliPath();
        auto gameId = games[selected].id; auto gameTitle = games[selected].title; auto weak = get_weak(); auto dispatcher = window.DispatcherQueue();
        status.Text(appText("message.checking_rom_hash"));
        std::thread([weak, dispatcher, rom, workspace, cli, gameId, gameTitle] {
            bool matched = false; SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE}; HANDLE reader = nullptr, writer = nullptr;
            if (CreatePipe(&reader, &writer, &security, 0)) {
                SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
                std::wstring cmd = quoteArg(cli.wstring()) + L" --workspace " + quoteArg(workspace.wstring()) +
                    L" rom identify " + quoteArg(rom.wstring()) + L" --expected " + quoteArg(gameId) + L" --json";
                STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = writer; si.hStdError = writer; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
                PROCESS_INFORMATION pi{}; bool started = CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, workspace.c_str(), &si, &pi) != FALSE;
                CloseHandle(writer);
                if (started) {
                    CloseHandle(pi.hThread); std::string output; char buffer[4096]; DWORD count = 0;
                    while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count) output.append(buffer, count);
                    WaitForSingleObject(pi.hProcess, INFINITE); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess);
                    try { auto result = nlohmann::json::parse(output); matched = code == 0 && result.value("matched", false) && result.value("expected", std::string()) == to_string(gameId) && result.at("game").at("id") == to_string(gameId); } catch (...) { }
                }
                CloseHandle(reader);
            }
            dispatcher.TryEnqueue([weak, matched, rom, gameId, gameTitle] {
                auto self = weak.get(); if (!self) return;
                if (!matched) {
                    if (!self->games.empty() && self->games[self->selected].id == gameId && self->status) self->status.Text(appText("windows.main.rom_was_not_changed"));
                    MessageBoxW(GetActiveWindow(), appText("windows.rom.not_verified").c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONWARNING); return;
                }
                try {
                    auto file = preferencesFile(); auto existing = readGamePreferences(file); auto id = to_string(gameId);
                    std::optional<fs::path> save; int scale = 2;
                    if (existing.contains(id)) { auto const& value = existing[id]; scale = value.at("scale").get<int>(); if (value.contains("save") && value["save"].is_string()) save = fs::u8path(value["save"].get<std::string>()); }
                    saveGamePreference(file, id, {rom, save, scale});
                    if (!self->games.empty() && self->games[self->selected].id == gameId) { self->refreshGamePreferences(); self->status.Text(formatLocalized(appText("windows.rom.verified_saved"), {{L"game", gameTitle}})); }
                } catch (const std::exception& e) { auto message = formatLocalized(appText("errors.save_game_settings"), {{L"error", displayError(e)}}); MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR); }
            });
        }).detach();
    }
    std::optional<GamePreference> currentGamePreference() const {
        if (games.empty()) return std::nullopt;
        auto entries = readGamePreferences(preferencesFile()); const auto id = to_string(games[selected].id);
        if (!entries.contains(id)) return std::nullopt;
        const auto& value = entries.at(id); std::optional<fs::path> save;
        if (value.contains("save") && value.at("save").is_string()) save = fs::u8path(value.at("save").get<std::string>());
        return GamePreference{fs::u8path(value.at("rom").get<std::string>()), save, value.at("scale").get<int>()};
    }
    void refreshGamePreferences() {
        if (!preferenceSummary || !gameScale) return;
        try {
            const auto pref = currentGamePreference();
            gameScale.IsEnabled(pref.has_value()); chooseSaveButton.IsEnabled(pref.has_value());
            clearSaveButton.IsEnabled(pref && pref->save.has_value());
            if (!pref) { preferenceSummary.Text(appText("windows.main.no_rom_selected_choose_a_rom_to_configure_this_game")); gameScale.SelectedIndex(-1); return; }
            preferenceSummary.Text(formatLocalized(appText("windows.game_preferences.summary"), {{L"rom", pref->rom.wstring()}, {L"save", pref->save ? pref->save->wstring() : appText("windows.main.none")}}));
            if (gameScale.SelectedIndex() != pref->scale - 1) gameScale.SelectedIndex(pref->scale - 1);
        } catch (const std::exception& e) {
            preferenceSummary.Text(formatLocalized(appText("errors.read_game_settings"), {{L"error", displayError(e)}}));
            gameScale.IsEnabled(false); chooseSaveButton.IsEnabled(false); clearSaveButton.IsEnabled(false);
        }
    }
    void chooseSave() {
        try {
            auto pref = currentGamePreference(); if (!pref) return;
            wchar_t filename[32768]{}; OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = GetActiveWindow();
            const auto filter = appText("windows.file_filter.save") + L'\0' + L"*.srm;*.sav" + L'\0' + appText("windows.file_filter.all") + L'\0' + L"*.*" + L'\0';
            const auto title = appText("windows.file_picker.save");
            dialog.lpstrFilter = filter.c_str();
            dialog.lpstrFile = filename; dialog.nMaxFile = static_cast<DWORD>(std::size(filename));
            dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; dialog.lpstrTitle = title.c_str();
            if (!GetOpenFileNameW(&dialog)) return;
            pref->save = fs::path(filename); saveGamePreference(preferencesFile(), to_string(games[selected].id), *pref);
            refreshGamePreferences(); status.Text(appText("windows.main.save_selected_game_testing_uses_a_copy"));
        } catch (const std::exception& e) { auto message = formatLocalized(appText("errors.save_game_settings"), {{L"error", displayError(e)}}); MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR); }
    }
    void clearSave() {
        try { auto pref = currentGamePreference(); if (!pref) return; pref->save.reset(); saveGamePreference(preferencesFile(), to_string(games[selected].id), *pref); refreshGamePreferences(); status.Text(appText("windows.main.save_selection_cleared")); }
        catch (const std::exception& e) { auto message = formatLocalized(appText("errors.save_game_settings"), {{L"error", displayError(e)}}); MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR); }
    }
    void changeGameScale(int scale) {
        if (scale < 1 || scale > 6) return;
        try { auto pref = currentGamePreference(); if (!pref || pref->scale == scale) return; pref->scale = scale; saveGamePreference(preferencesFile(), to_string(games[selected].id), *pref); status.Text(appText("windows.main.game_scale_saved")); }
        catch (const std::exception& e) { auto message = formatLocalized(appText("windows.game_scale.save_failed"), {{L"error", displayError(e)}}); MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR); refreshGamePreferences(); }
    }
    void launchGame() {
        if (games.empty()) return;
        if (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT) { status.Text(appText("windows.main.a_game_test_is_already_running")); return; }
        if (gameSession) { CloseHandle(gameSession); gameSession = nullptr; }
        if (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) { status.Text(appText("windows.main.close_workshop_before_starting_a_game_test")); return; }
        try {
            const auto current = readSelectedCatalog();
            if (current.layout != games[selected].layout || !current.gameTesting)
                throw LocalizedError("windows.errors.game_test_prerequisites_are_unavailable_check_the_game_files_and_refre");
            const auto pref = currentGamePreference();
            if (!pref || !fs::is_regular_file(pref->rom)) throw LocalizedError("windows.errors.choose_a_valid_rom_first");
            if (pref->save && !fs::is_regular_file(*pref->save)) throw LocalizedError("windows.errors.the_selected_save_file_is_unavailable");
            const auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
            const auto retroarch = fs::u8path(settings.at("retroarch").get<std::string>());
            const auto cores = fs::u8path(settings.at("retroarch_cores").get<std::string>());
            const auto sessions = fs::u8path(settings.at("test_sessions").get<std::string>());
            const auto cli = cliPath();
            if (!fs::is_regular_file(cli)) throw LocalizedError("windows.errors.the_development_cli_is_unavailable");
            const RuntimePaths paths{cli, cli.parent_path() / L"retro-canvas.exe", retroarch, cores, current.layout.parent_path() / L"profile.json", sessions};
            const auto issues = checkGameRuntime(paths);
            if (!issues.empty()) throw std::runtime_error(to_string(hstring(runtimeMessage(issues.front()))));
            const auto process = startGameSession({root, cli, pref->rom, retroarch, cores, sessions, games[selected].id, pref->scale, pref->save}, quoteArg);
            gameSession = process.process; gameSessionTitle = games[selected].title;
            if (!process.monitor) { status.Text(appText("windows.main.game_test_started_but_its_progress_cannot_be_displayed")); return; }
            const auto generation = ++gameSessionGeneration; auto weak = get_weak(); auto dispatcher = window.DispatcherQueue();
            status.Text(formatLocalized(appText("windows.game_test.starting"), {{L"game", gameSessionTitle}}));
            std::thread([weak, dispatcher, generation, process] {
                monitorGameSession(process.reader, process.monitor,
                    [weak, dispatcher, generation] {
                        try {
                            if (!dispatcher.TryEnqueue([weak, generation] { if (auto self = weak.get(); self && self->gameSessionGeneration == generation && self->status) self->status.Text(appText("windows.main.game_test_running_close_the_game_or_panel_to_end_it")); }))
                                OutputDebugStringW(L"Could not dispatch game session start status.\n");
                        } catch (const winrt::hresult_error&) { OutputDebugStringW(L"Could not dispatch game session start status.\n"); }
                    },
                    [weak, dispatcher, generation](DWORD code, bool startedEvent, const std::string& detail) {
                        try {
                            if (!dispatcher.TryEnqueue([weak, generation, code, startedEvent, detail] {
                                auto self = weak.get(); if (!self || self->gameSessionGeneration != generation || !self->status) return;
                                if (code == 0 && startedEvent) self->status.Text(appText("windows.main.game_test_completed"));
                                else self->status.Text(appText("windows.main.game_test_failed") + (detail.empty() ? std::wstring() : L" " + wide(detail)));
                            })) OutputDebugStringW(L"Could not dispatch game session completion status.\n");
                        } catch (const winrt::hresult_error&) { OutputDebugStringW(L"Could not dispatch game session completion status.\n"); }
                    });
            }).detach();
        } catch (const std::exception& e) { status.Text(formatLocalized(appText("windows.game_test.start_failed"), {{L"error", displayError(e)}})); }
    }
    static void openFiles(const Game& game) {
        const auto folder = appText("windows.open_files.folder"), layout = appText("windows.open_files.layout"),
                   components = appText("windows.open_files.components"), sample = appText("windows.open_files.sample");
        const auto title = appText("windows.app_title"), instruction = appText("windows.main.open_files");
        const TASKDIALOG_BUTTON choices[] = {{100, folder.c_str()}, {101, layout.c_str()}, {102, components.c_str()}, {103, sample.c_str()}};
        TASKDIALOGCONFIG config{}; config.cbSize = sizeof(config); config.hwndParent = GetActiveWindow();
        config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
        config.dwCommonButtons = TDCBF_CLOSE_BUTTON; config.pszWindowTitle = title.c_str();
        config.pszMainInstruction = instruction.c_str(); config.pszContent = game.title.c_str(); config.cButtons = static_cast<UINT>(std::size(choices)); config.pButtons = choices;
        int choice = 0; if (FAILED(TaskDialogIndirect(&config, &choice, nullptr, nullptr))) return;
        fs::path target;
        switch (choice) {
            case 100: target = game.layout.parent_path(); break;
            case 101: target = game.layout; break;
            case 102: target = game.layout.parent_path() / L"components.json"; break;
            case 103: target = game.sample; break;
            default: return;
        }
        if (target.empty() || reinterpret_cast<INT_PTR>(ShellExecuteW(config.hwndParent, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            MessageBoxW(config.hwndParent, appText("windows.open_files.failed").c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR);
    }
    static fs::path executableDirectory() {
        std::vector<wchar_t> path(32768); DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!size || size >= path.size()) throw LocalizedError("windows.errors.cannot_locate_the_application_directory");
        return fs::path(std::wstring(path.data(), size)).parent_path();
    }
    fs::path cliPath() const { return packaged ? toolRoot / L"bin/retro-canvas-cli.exe" : toolRoot / L"build/native/retro-canvas-cli.exe"; }
    WorkspaceActions workspaceActions() {
        return {toolRoot, packaged,
            [this] { return (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) ||
                            (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT); },
            [this] { return (workshop && WaitForSingleObject(workshop, 0) != WAIT_OBJECT_0) ||
                            (gameSession && WaitForSingleObject(gameSession, 0) != WAIT_OBJECT_0); },
            [] { return envPath(L"APPDATA") / L"Retro Canvas/logs"; },
            [this](const char* key, const wchar_t* fallback) { return text(key, fallback); },
            [this](const RuntimeIssue& issue) { return runtimeMessage(issue); }};
    }
    std::wstring text(const char* key, const wchar_t* fallback) const {
        (void)fallback;
        return appText(key);
    }
    std::wstring runtimeMessage(const RuntimeIssue& issue) const {
        std::map<std::wstring, std::wstring> values;
        for (const auto& [key, value] : issue.parameters) {
            values.emplace(wide(key), wide(value));
        }
        return formatLocalizedValues(text(issue.messageKey.c_str(), wide(issue.messageKey).c_str()), values);
    }
    void validate() {
        if (games.empty()) return;
        const auto generation = ++validationGeneration;
        const auto cli = cliPath();
        const auto workspace = root;
        const auto gameId = games[selected].id;
        if (validationWarning) validationWarning.Visibility(Visibility::Collapsed);
        auto weak = get_weak();
        auto dispatcher = window.DispatcherQueue();
        std::thread([weak, dispatcher, cli, workspace, gameId, generation] {
            ValidationResult state = ValidationResult::unavailable;
            std::wstring result;
            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
            HANDLE reader = nullptr, writer = nullptr;
            if (CreatePipe(&reader, &writer, &security, 0)) {
                SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
                std::wstring cmd = quoteArg(cli.wstring()) + L" --workspace " + quoteArg(workspace.wstring()) + L" validate " + quoteArg(gameId) + L" --json";
                STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
                si.hStdOutput = writer; si.hStdError = writer; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
                PROCESS_INFORMATION pi{};
                const bool started = CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, workspace.c_str(), &si, &pi) != FALSE;
                CloseHandle(writer);
                if (started) {
                    CloseHandle(pi.hThread);
                    std::string output; char buffer[4096]; DWORD count = 0;
                    while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count) output.append(buffer, count);
                    WaitForSingleObject(pi.hProcess, INFINITE); DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess);
                    try {
                        auto report = nlohmann::json::parse(output);
                        state = classifyValidationReport(code, report);
                        if (state == ValidationResult::issues) {
                            for (auto const& layout : report["layouts"]) {
                                if (layout.contains("error") && layout["error"].is_string()) result += L"\n" + wide(layout["error"].get<std::string>());
                                if (!layout.contains("issues") || !layout["issues"].is_array()) continue;
                                for (auto const& issue : layout["issues"]) {
                                    if (issue.value("kind", std::string{}) == "invalid_layout" && issue.contains("path") && issue["path"].is_string() && issue.contains("message") && issue["message"].is_string()) {
                                        result += L"\n" + wide(issue["path"].get<std::string>()) + L": " + wide(issue["message"].get<std::string>());
                                    }
                                    else if (issue.contains("component") && issue["component"].is_string()) result += L"\n" + formatLocalized(appText("windows.validation.outside_canvas"), {{L"component", wide(issue["component"].get<std::string>())}});
                                    else if (issue.contains("components") && issue["components"].is_array()) {
                                        std::wstring components; bool first = true;
                                        for (auto const& name : issue["components"]) if (name.is_string()) { if (!first) components += L" + "; components += wide(name.get<std::string>()); first = false; }
                                        result += L"\n" + formatLocalized(appText("windows.validation.overlap"), {{L"components", components}});
                                    }
                                }
                            }
                        }
                    } catch (...) { }
                }
                CloseHandle(reader);
            }
            dispatcher.TryEnqueue([weak, generation, state, result] {
                if (auto self = weak.get(); self && self->validationGeneration == generation && self->validation && self->validationWarning) {
                    if (state == ValidationResult::valid) { self->validationWarning.Visibility(Visibility::Collapsed); return; }
                    const bool issues = state == ValidationResult::issues;
                    StackPanel header; header.Orientation(Orientation::Horizontal); header.Spacing(8);
                    SymbolIcon icon(Symbol::Important); header.Children().Append(icon);
                    header.Children().Append(label(issues ? appText("ui.layout_issues_found") : appText("ui.validation_unavailable"), 13));
                    self->validationWarning.Header(header);
                    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(self->validationWarning, issues ? appText("ui.layout_issues_found") : appText("ui.validation_unavailable"));
                    self->validation.Text(issues ? (result.empty() ? std::wstring{} : result.substr(1)) : appText("windows.validation.unavailable_detail"));
                    self->validationWarning.Visibility(Visibility::Visible);
                }
            });
        }).detach();
    }
    std::vector<Game> readCatalog(const std::wstring& game = {}) const {
        return readGameCatalog(cliPath(), root, game, quoteArg);
    }
    Game readSelectedCatalog() {
        auto& listed = games[selected];
        bool markerChanged = false;
        auto current = refreshSelectedGame(listed, readCatalog(listed.id), markerChanged);
        if (markerChanged) {
            for (const auto& entry : navigation.MenuItems()) {
                auto item = entry.try_as<NavigationViewItem>();
                if (item && item.Tag() && unbox_value<uint32_t>(item.Tag()) == selected) {
                    updateGameRow(item, listed);
                    break;
                }
            }
        }
        return current;
    }
    std::wstring catalogError;
    void load() {
        catalogError.clear();
        try { games = readCatalog(); }
        catch (const std::exception& e) { games.clear(); catalogError = formatLocalized(appText("windows.catalog.load_failed"), {{L"error", displayError(e)}}); }
        std::sort(games.begin(), games.end(), [](auto const& a, auto const& b) { return a.title < b.title; });
        selected = 0;
    }
    void launch() {
        if (games.empty()) return;
        if (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT) { status.Text(appText("windows.main.close_the_game_test_before_opening_workshop")); return; }
        if (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) { status.Text(appText("windows.main.a_workshop_is_already_open_close_it_before_opening_anot")); return; }
        try {
            const auto current = readSelectedCatalog();
            if (current.layout != games[selected].layout || !current.workshopReady)
                throw LocalizedError("windows.errors.workshop_resources_are_unavailable_check_the_game_files_and_refresh_th");
        } catch (const std::exception& e) { status.Text(displayError(e)); return; }
        if (workshop) { CloseHandle(workshop); workshop = nullptr; }
        auto cli = cliPath();
        if (!fs::exists(cli)) { status.Text(appText("windows.main.workshop_cli_not_found_build_the_windows_cli_first")); return; }
        std::wstring cmd = L"\"" + cli.wstring() + L"\" --workspace \"" + root.wstring() + L"\" workshop " + games[selected].id + L" --scale " + std::to_wstring(workshopScale);
        STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
        if (!CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, root.c_str(), &si, &pi)) { status.Text(appText("windows.main.could_not_start_workshop")); return; }
        CloseHandle(pi.hThread); workshop = pi.hProcess; workshopTitle = games[selected].title;
        status.Text(formatLocalized(appText("windows.workshop.starting"), {{L"game", workshopTitle}}));
        HANDLE waitHandle = nullptr; auto generation = ++workshopGeneration;
        if (DuplicateHandle(GetCurrentProcess(), workshop, GetCurrentProcess(), &waitHandle, SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0)) {
            auto weak = get_weak(); auto dispatcher = window.DispatcherQueue();
            std::thread([weak, dispatcher, generation, waitHandle] {
                WaitForSingleObject(waitHandle, INFINITE); DWORD code = 1; GetExitCodeProcess(waitHandle, &code); CloseHandle(waitHandle);
                dispatcher.TryEnqueue([weak, generation, code] {
                    if (auto self = weak.get(); self && self->workshopGeneration == generation && self->status)
                        self->status.Text(code == 0 ? appText("windows.main.workshop_closed") : appText("windows.main.workshop_failed_check_the_cli_and_its_dependencies"));
                });
            }).detach();
        }
    }
    void refreshGames() {
        const auto id = games.empty() ? std::wstring{} : games[selected].id;
        load();
        auto game = std::find_if(games.begin(), games.end(), [&](const Game& item) { return item.id == id; });
        if (game != games.end()) selected = static_cast<size_t>(game - games.begin());
        showGames(); showGame();
    }
    void showGame() {
        ++validationGeneration;
        ++watcherGeneration;
        watcher.reset();
        content.Children().Clear();
        if (games.empty()) {
            const std::wstring emptyMessage = root.empty() ? (packaged ? appText("windows.main.no_workspace_selected_open_settings_to_create_or_select") : appText("windows.main.no_workspace_found_this_development_build_needs_the_ret"))
                                                           : appText("windows.main.no_games_are_registered_in_this_workspace");
            content.Children().Append(label(!catalogError.empty() ? catalogError : (!startupWarning.empty() ? startupWarning : emptyMessage), 18));

            return;
        }
        auto g = games[selected];
        std::wstring selectedError;
        if (!g.layout.empty()) {
            try {
                auto current = readSelectedCatalog();
                if (current.layout != g.layout)
                    throw LocalizedError("windows.errors.the_indexed_layout_changed_refresh_games_to_continue");
                g = std::move(current);
            } catch (const std::exception& e) {
                selectedError = displayError(e); g.workshopReady = false; g.gameTesting = false;
            }
        }
        Grid heading; heading.ColumnSpacing(16); ColumnDefinition titleColumn, systemColumn;
        titleColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); systemColumn.Width(GridLengthHelper::Auto());
        heading.ColumnDefinitions().Append(titleColumn); heading.ColumnDefinitions().Append(systemColumn);
        auto title = label(g.title, 32); title.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); heading.Children().Append(title);
        auto system = label(g.system, 14); system.VerticalAlignment(VerticalAlignment::Center); Grid::SetColumn(system, 1); heading.Children().Append(system); content.Children().Append(heading);
        content.Children().Append(label(appText("ui.design_preview_and_validate_this_games_panel"), 16));

        gameAttention = InfoBar();
        gameAttention.Title(appText("ui.some_features_need_attention"));
        gameAttention.Severity(InfoBarSeverity::Warning);
        gameAttention.IsClosable(false);
        gameAttention.CornerRadius(CornerRadius{10,10,10,10});
        StackPanel attentionBody; attentionBody.Spacing(8); attentionBody.Padding(Thickness{0,0,0,12});
        gameAttentionMessage = label(L"", 14);
        attentionBody.Children().Append(gameAttentionMessage);
        StackPanel attentionActions; attentionActions.Orientation(Orientation::Horizontal); attentionActions.Spacing(8);
        gameAttentionSettings = button(appText("ui.settings"));
        gameAttentionSettings.Click([this](auto&&, auto&&) { showSettings(); });
        attentionActions.Children().Append(gameAttentionSettings);
        if (!g.layout.empty()) {
            auto recheck = button(appText("ui.recheck"));
            recheck.Click([this](auto&&, auto&&) { showGame(); });
            attentionActions.Children().Append(recheck);
        }
        attentionBody.Children().Append(attentionActions);
        gameAttention.Content(attentionBody);
        content.Children().Append(gameAttention);
        const bool gameTesting = updateGameAttention(games[selected], g.gameTesting, selectedError);
        if (!selectedError.empty() || g.layout.empty()) return;
        auto card = StackPanel(); card.Spacing(10); card.Padding(Thickness{24,24,24,24});
        card.Children().Append(label(appText("ui.workshop"), 13)); card.Children().Append(label(appText("ui.preview_your_layout"), 22));
        card.Children().Append(label(appText("ui.preview_the_panel_with_simulated_data_saved_changes_appear_a")));
        auto run = button(appText("ui.open_workshop")); run.Style(Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>()); run.Click([this](auto&&, auto&&){ launch(); });
        run.IsEnabled(g.workshopReady);
        auto scales = ComboBox(); for (int i=1; i<=6; ++i) scales.Items().Append(box_value(std::to_wstring(i) + L"×"));
        scales.SelectedIndex(workshopScale - 1); scales.SelectionChanged([this](auto&& sender, auto&&){ workshopScale = sender.template as<ComboBox>().SelectedIndex() + 1; });
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(scales, appText("windows.main.workshop_scale"));
        Grid actions; actions.ColumnSpacing(12); actions.RowSpacing(8); ColumnDefinition runColumn, scaleColumn;
        runColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); scaleColumn.Width(GridLengthHelper::Auto());
        actions.ColumnDefinitions().Append(runColumn); actions.ColumnDefinitions().Append(scaleColumn);
        actions.RowDefinitions().Append(RowDefinition()); actions.RowDefinitions().Append(RowDefinition());
        run.HorizontalAlignment(HorizontalAlignment::Left); actions.Children().Append(run); Grid::SetColumn(scales, 1); actions.Children().Append(scales);
        auto weakScale = make_weak(scales); actions.SizeChanged([weakScale](auto&&, SizeChangedEventArgs const& e) {
            if (auto scale = weakScale.get()) { bool compact = e.NewSize().Width < 260; Grid::SetColumn(scale, compact ? 0 : 1); Grid::SetRow(scale, compact ? 1 : 0); }
        });
        card.Children().Append(actions);
        validationWarning = Expander(); validationWarning.Visibility(Visibility::Collapsed);
        validation = label(L"", 13); validation.IsTextSelectionEnabled(true); validationWarning.Content(validation); card.Children().Append(validationWarning);
        Border cardFrame = cardSurface(); cardFrame.CornerRadius(CornerRadius{12,12,12,12});
        Grid cardLayout; ColumnDefinition illustrationColumn, detailsColumn;
        illustrationColumn.Width(GridLengthHelper::FromValueAndType(192, GridUnitType::Pixel)); detailsColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        cardLayout.ColumnDefinitions().Append(illustrationColumn); cardLayout.ColumnDefinitions().Append(detailsColumn);
        Image illustration{nullptr}; std::vector<wchar_t> exePath(32768); auto exeSize = GetModuleFileNameW(nullptr, exePath.data(), static_cast<DWORD>(exePath.size()));
        if (exeSize && exeSize < exePath.size()) {
            auto art = fs::path(std::wstring(exePath.data(), exeSize)).parent_path() / L"artwork" / (g.id + L".png");
            if (!fs::exists(art)) art = art.parent_path() / L"default.png";
            if (fs::exists(art)) {
                Image image; illustration = image; image.Width(160); image.Height(110); image.Stretch(Stretch::Uniform); image.HorizontalAlignment(HorizontalAlignment::Center); image.VerticalAlignment(VerticalAlignment::Center);
                Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(image, formatLocalized(appText("windows.artwork.accessibility"), {{L"game", g.title}}));
                image.Source(Microsoft::UI::Xaml::Media::Imaging::BitmapImage(Windows::Foundation::Uri(L"file:///" + art.generic_wstring()))); cardLayout.Children().Append(image);
            }
        }
        if (illustration) {
            auto weakImage = make_weak(illustration); auto weakColumn = make_weak(illustrationColumn);
            cardLayout.SizeChanged([weakImage, weakColumn](auto&&, SizeChangedEventArgs const& e) {
                auto image = weakImage.get(); auto column = weakColumn.get(); if (!image || !column) return;
                const bool compact = e.NewSize().Width < 440;
                image.Visibility(compact ? Visibility::Collapsed : Visibility::Visible);
                column.Width(GridLengthHelper::FromValueAndType(compact ? 0 : 192, GridUnitType::Pixel));
            });
        }
        Grid::SetColumn(card, 1); cardLayout.Children().Append(card); cardFrame.Child(cardLayout); content.Children().Append(cardFrame);
        StackPanel monitorRow; monitorRow.Spacing(8);
        monitorStatus = label(L"", 13); monitorStatus.Visibility(Visibility::Collapsed); monitorRow.Children().Append(monitorStatus);
        retryValidation = button(appText("windows.main.retry_validation")); retryValidation.Visibility(Visibility::Collapsed);
        retryValidation.Click([this](auto&&, auto&&) { validate(); }); monitorRow.Children().Append(retryValidation);
        content.Children().Append(monitorRow);
        content.Children().Append(label(appText("ui.game_tools"), 20));
        auto tiles = Grid(); tiles.ColumnSpacing(12); tiles.RowSpacing(12);
        ColumnDefinition firstColumn, secondColumn; firstColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); secondColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); tiles.ColumnDefinitions().Append(firstColumn); tiles.ColumnDefinitions().Append(secondColumn);
        for (int i=0; i<4; ++i) tiles.RowDefinitions().Append(RowDefinition());
        auto makeTile = [&](std::wstring const& heading, std::wstring const& detail, int column, int row) {
            StackPanel body; body.Spacing(4); auto name = label(heading, 16); name.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); body.Children().Append(name); body.Children().Append(label(detail, 12));
            Button tile; tile.Style(Resources().Lookup(box_value(L"SubtleButtonStyle")).as<Style>()); tile.Content(body); tile.HorizontalAlignment(HorizontalAlignment::Stretch); tile.HorizontalContentAlignment(HorizontalAlignment::Left); tile.Padding(Thickness{16,14,16,14}); tile.CornerRadius(CornerRadius{8,8,8,8});
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(tile, heading + L". " + detail);
            auto frame = cardSurface(); frame.Child(tile); Grid::SetColumn(frame, column); Grid::SetRow(frame, row); tiles.Children().Append(frame); return tile;
        };
        auto open = makeTile(appText("windows.main.open_files"), appText("windows.main.layout_components_images_and_sample_data"), 0, 0); auto game = g;
        open.Click([this](auto&&, auto&&) {
            try {
                const auto current = readSelectedCatalog();
                if (current.layout != games[selected].layout)
                    throw LocalizedError("windows.errors.the_indexed_layout_changed_refresh_games_to_continue");
                openFiles(current);
            } catch (const std::exception& e) { status.Text(displayError(e)); }
        });
        auto gameTile = makeTile(appText("ui.test_with_game"), appText("windows.main.uses_a_copy_of_your_game_files"), 1, 0);
        gameTile.IsEnabled(gameTesting); gameTile.Click([this](auto&&, auto&&){ launchGame(); });
        auto captureTile = makeTile(appText("message.capture_console_screens"), appText("windows.main.save_both_screens_from_the_connected_console"), 0, 1);
        captureTile.Click([this](auto&&, auto&&) { captureConsole(); });
        auto sessionsTile = makeTile(appText("windows.main.manage_test_sessions"), appText("windows.main.review_and_move_saved_sessions"), 1, 1); sessionsTile.Click([this, game](auto&&, auto&&) { showSessions(game); });
        auto a = make_weak(open.Parent().as<Border>()), b = make_weak(gameTile.Parent().as<Border>()), c = make_weak(captureTile.Parent().as<Border>()), d = make_weak(sessionsTile.Parent().as<Border>()); auto second = make_weak(secondColumn);
        tiles.SizeChanged([a,b,c,d,second](auto&&, SizeChangedEventArgs const& e) {
            auto t0=a.get(), t1=b.get(), t2=c.get(), t3=d.get(); auto column = second.get(); if (!t0 || !t1 || !t2 || !t3 || !column) return;
            bool compact = e.NewSize().Width < 600;
            column.Width(GridLengthHelper::FromValueAndType(compact ? 0 : 1, compact ? GridUnitType::Pixel : GridUnitType::Star));
            Grid::SetColumn(t1, compact ? 0 : 1); Grid::SetRow(t1, compact ? 1 : 0);
            Grid::SetRow(t2, compact ? 2 : 1); Grid::SetColumn(t3, compact ? 0 : 1); Grid::SetRow(t3, compact ? 3 : 1);
        });
        content.Children().Append(tiles);
        status = label(!startupWarning.empty() ? startupWarning : (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT ? formatLocalized(appText("windows.game_test.running"), {{L"game", gameSessionTitle}}) : (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT ? formatLocalized(appText("windows.workshop.running"), {{L"game", workshopTitle}}) : appText("windows.main.development_preview"))), 13); content.Children().Append(status);
        content.Children().Append(label(appText("windows.main.game_test_files"), 20));
        preferenceSummary = label(L"", 13); content.Children().Append(preferenceSummary);
        StackPanel fileActions; fileActions.Spacing(8);
        auto choose = button(appText("ui.choose_rom")); choose.Click([this](auto&&,auto&&){ chooseRom(); }); fileActions.Children().Append(choose);
        chooseSaveButton = button(appText("windows.main.choose_save")); chooseSaveButton.Click([this](auto&&,auto&&){ chooseSave(); }); fileActions.Children().Append(chooseSaveButton);
        clearSaveButton = button(appText("windows.main.remove_save_selection")); clearSaveButton.Click([this](auto&&,auto&&){ clearSave(); }); fileActions.Children().Append(clearSaveButton);
        content.Children().Append(fileActions);
        content.Children().Append(label(appText("ui.game_scale"), 14));
        gameScale = ComboBox(); for (int i = 1; i <= 6; ++i) gameScale.Items().Append(box_value(std::to_wstring(i) + L"×"));
        gameScale.SelectionChanged([this](auto&& sender, auto&&) { changeGameScale(sender.template as<ComboBox>().SelectedIndex() + 1); });
        content.Children().Append(gameScale);
        content.Children().Append(label(appText("windows.main.local_game_captures_are_not_yet_available")));
        refreshGamePreferences();
        auto weak = get_weak(); auto dispatcher = window.DispatcherQueue(); auto currentWatcher = watcherGeneration;
        watcher = std::make_unique<WorkspaceWatch>(root, g.layout.parent_path(), [weak, dispatcher, currentWatcher, run, gameTile](bool ok) {
            dispatcher.TryEnqueue([weak, currentWatcher, ok, run, gameTile] {
                if (auto self = weak.get(); self && self->watcherGeneration == currentWatcher) {
                    if (ok) {
                        try {
                            const auto item = self->readSelectedCatalog();
                            const bool sameLayout = item.layout == self->games[self->selected].layout;
                            run.IsEnabled(sameLayout && item.workshopReady);
                            const auto error = sameLayout ? std::wstring{} :
                                appText("catalog.refresh_required");
                            gameTile.IsEnabled(self->updateGameAttention(item, item.gameTesting, error));
                            if (sameLayout) self->validate();
                            else { ++self->validationGeneration; self->validationWarning.Visibility(Visibility::Collapsed); }
                        } catch (const std::exception& e) {
                            run.IsEnabled(false); gameTile.IsEnabled(false);
                            ++self->validationGeneration; self->validationWarning.Visibility(Visibility::Collapsed);
                            self->updateGameAttention(self->games[self->selected], false, displayError(e));
                        }
                    }
                    else { self->monitorStatus.Text(appText("windows.main.automatic_monitoring_is_unavailable_retry_validation_af")); self->monitorStatus.Visibility(Visibility::Visible); self->retryValidation.Visibility(Visibility::Visible); }
                }
            });
        });
        if (!watcher->available()) { monitorStatus.Text(appText("windows.main.automatic_monitoring_is_unavailable_retry_validation_af")); monitorStatus.Visibility(Visibility::Visible); retryValidation.Visibility(Visibility::Visible); }
        validate();
    }
    void captureConsole() {
        if (capturingConsole) { if (status) status.Text(appText("windows.main.console_capture_is_already_running")); return; }
        const auto cli=cliPath(), workspace=root;
        if (!fs::is_regular_file(cli)) { if(status) status.Text(appText("windows.main.console_capture_requires_the_retro_canvas_cli")); return; }
        capturingConsole=true;
        if(status) status.Text(appText("windows.main.capturing_both_console_screens"));
        auto weak=get_weak(); auto dispatcher=window.DispatcherQueue();
        std::thread([weak,dispatcher,cli,workspace] {
            std::string output; DWORD exitCode=1;
            SECURITY_ATTRIBUTES security{sizeof(security),nullptr,TRUE}; HANDLE reader=nullptr,writer=nullptr;
            if(CreatePipe(&reader,&writer,&security,0)) {
                SetHandleInformation(reader,HANDLE_FLAG_INHERIT,0);
                auto command=quoteArg(cli.wstring())+L" --workspace "+quoteArg(workspace.wstring())+L" capture console --json";
                STARTUPINFOW si{}; si.cb=sizeof(si); si.dwFlags=STARTF_USESTDHANDLES; si.hStdOutput=writer; si.hStdError=writer; si.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
                PROCESS_INFORMATION pi{};
                const bool started=CreateProcessW(cli.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,workspace.c_str(),&si,&pi)!=FALSE;
                CloseHandle(writer);
                if(started) {
                    CloseHandle(pi.hThread); char buffer[4096]; DWORD count=0;
                    while(ReadFile(reader,buffer,sizeof(buffer),&count,nullptr)&&count) { if(output.size()<65536)output.append(buffer,count); }
                    WaitForSingleObject(pi.hProcess,INFINITE); GetExitCodeProcess(pi.hProcess,&exitCode); CloseHandle(pi.hProcess);
                }
                CloseHandle(reader);
            }
            std::wstring message=appText("windows.capture.failed_detail"); fs::path folder;
            try {
                const auto event=nlohmann::json::parse(output);
                if(exitCode==0 && event.value("version",0)==1 && event.value("event",std::string())=="capture_complete") {
                    const auto top=fs::u8path(event.at("top").get<std::string>()), bottom=fs::u8path(event.at("bottom").get<std::string>());
                    if(!fs::is_regular_file(top)||!fs::is_regular_file(bottom)||top.parent_path()!=bottom.parent_path()) throw LocalizedError("windows.errors.invalid_capture_result");
                    folder=top.parent_path(); message=formatLocalized(appText("windows.capture.saved_prompt"), {{L"top", top.wstring()}, {L"bottom", bottom.wstring()}});
                } else if(event.value("event",std::string())=="error" && event.contains("detail") && event["detail"].is_string()) message=formatLocalized(appText("windows.capture.error"), {{L"error", wide(event["detail"].get<std::string>())}});
            } catch (...) { }
            dispatcher.TryEnqueue([weak,folder,message] {
                if(auto self=weak.get()) {
                    self->capturingConsole=false;
                    if(self->status) self->status.Text(folder.empty()?appText("windows.main.console_capture_failed"):appText("windows.main.console_screenshots_saved"));
                    const auto answer=MessageBoxW(GetActiveWindow(),message.c_str(),appText("windows.capture.title").c_str(),folder.empty()?MB_OK|MB_ICONERROR:MB_YESNO|MB_ICONINFORMATION);
                    if(!folder.empty() && answer==IDYES) ShellExecuteW(GetActiveWindow(),L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                }
            });
        }).detach();
    }
    void showSessions(const Game& game) {
        try {
            auto weak = get_weak();
            showGameSessions(window, settingsFile(), envPath(L"USERPROFILE"), game.id, game.title, [weak] {
                auto self = weak.get();
                return !self || (self->gameSession && WaitForSingleObject(self->gameSession, 0) != WAIT_OBJECT_0);
            }, [weak](const char* key) {
                if (auto self = weak.get()) return self->text(key, wide(key).c_str());
                return wide(key);
            });
        } catch (const std::exception& e) {
            auto message = formatLocalized(appText("windows.sessions.list_failed"), {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR);
        }
    }
    void showSettings() {
        try {
            auto weak = get_weak();
            showAppSettings(window, settingsFile(), envPath(L"USERPROFILE"),
                [this] { return root; },
                [this](const fs::path& workspace, const fs::path& current) {
                    workspaceActions().prepareForSettings(workspace, current);
                },
                [this](fs::path workspace) {
                    const bool changed = root != workspace; startupWarning.clear();
                    if (changed) { root = std::move(workspace); load(); showGames(); showGame(); }
                    else showGame();
                }, [weak](const char* key) {
                    if (auto self = weak.get()) return self->text(key, wide(key).c_str());
                    return wide(key);
                });
        } catch (const std::exception& e) {
            auto message = formatLocalized(appText("windows.settings.open_failed"), {{L"error", displayError(e)}});
            MessageBoxW(GetActiveWindow(), message.c_str(), appText("windows.app_name").c_str(), MB_OK | MB_ICONERROR);
        }
    }
    bool updateGameAttention(const Game& game, bool canTest, const std::wstring& catalogIssue) {
        std::wstring message;
        auto append = [&](const std::wstring& line) {
            if (!message.empty()) message += L"\n";
            message += line;
        };
        if (!catalogIssue.empty()) append(catalogIssue);
        if (!game.missingFiles.empty()) {
            auto missing = appText("catalog.missing_files");
            for (const auto& path : game.missingFiles) missing += L"\n" + wide(path);
            append(missing);
        }
        if (catalogIssue.empty() && !game.layout.empty() && !canTest)
            append(appText("requirements.live_testing_is_not_available_for_this_game_yet"));
        for (const auto& warning : game.warnings) {
            if (warning.at("code") == "missing_file") continue;
            const auto key = "catalog." + warning.at("code").get<std::string>();
            auto line = catalog.contains(key) ? appText(key.c_str()) : appText("windows.catalog.check_path");
            const auto pos = line.find(L"{path}");
            if (pos != std::wstring::npos) line.replace(pos, 6, wide(warning.at("path").get<std::string>()));
            append(line);
        }
        bool showSettingsAction = false;
        bool ready = catalogIssue.empty() && canTest;
        if (ready) {
            try {
                const auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
                const auto cli = cliPath();
                const RuntimePaths paths{cli, cli.parent_path() / L"retro-canvas.exe",
                    fs::u8path(settings.at("retroarch").get<std::string>()), fs::u8path(settings.at("retroarch_cores").get<std::string>()),
                    game.layout.parent_path() / L"profile.json", fs::u8path(settings.at("test_sessions").get<std::string>())};
                const auto issues = checkGameRuntime(paths);
                for (const auto& issue : issues) { append(runtimeMessage(issue)); showSettingsAction |= issue.settingsAction; }
                ready = issues.empty();
            } catch (const std::exception& e) {
                auto line = appText("errors.read_settings");
                const auto pos = line.find(L"{error}");
                if (pos != std::wstring::npos) line.replace(pos, 7, displayError(e));
                append(line);
                showSettingsAction = true;
                ready = false;
            }
        }
        gameAttentionMessage.Text(message);
        gameAttentionSettings.Visibility(showSettingsAction ? Visibility::Visible : Visibility::Collapsed);
        gameAttention.IsOpen(!message.empty());
        return ready;
    }
    void updateGameRow(const NavigationViewItem& item, const Game& game) {
        std::wstring description = game.title;
        if (game.warnings.empty()) {
            item.InfoBadge(nullptr);
        } else {
            InfoBadge badge;
            badge.Style(Resources().Lookup(box_value(L"CautionIconInfoBadgeStyle")).as<Style>());
            FontIconSource warning;
            warning.Glyph(L"\uE7BA");
            badge.IconSource(warning);
            item.InfoBadge(badge);
            description += L" - " + appText("catalog.warning_title");
        }
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(item, description + L", " + game.system);
        ToolTipService::SetToolTip(item, box_value(description));
    }
    void showGames() {
        updatingNavigation = true;
        navigation.MenuItems().Clear();
        auto choice = filter.SelectedIndex();
        std::vector<std::wstring> systems;
        for (const auto& game : games) {
            if (choice == 1 && game.system != L"GBA") continue;
            if (choice == 2 && game.system != L"SNES") continue;
            if (std::find(systems.begin(), systems.end(), game.system) == systems.end()) systems.push_back(game.system);
        }
        for (const auto& system : systems) {
            NavigationViewItemHeader header; header.Content(box_value(system)); navigation.MenuItems().Append(header);
            for (size_t i=0; i<games.size(); ++i) {
                if (games[i].system != system) continue;
                auto name = label(games[i].title, 14);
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
                updateGameRow(item, games[i]);
                navigation.MenuItems().Append(item); if (i == selected) navigation.SelectedItem(item);
            }
        }
        updatingNavigation = false;
    }
    void OnLaunched(LaunchActivatedEventArgs const&) {
        Resources().MergedDictionaries().Append(Microsoft::UI::Xaml::Controls::XamlControlsResources{});
        const auto appDirectory = executableDirectory();
        packaged = fs::is_regular_file(appDirectory / L"retro-canvas-package.json") &&
                   fs::is_regular_file(appDirectory / L"bin/retro-canvas-cli.exe");
        toolRoot = packaged ? appDirectory : WorkspaceActions::findDevelopmentWorkspace();
        root = packaged ? fs::path{} : toolRoot;
        auto workspace = workspaceActions().initialize(root,
            [] { return settingsFile(); }, [] { return envPath(L"USERPROFILE"); });
        root = std::move(workspace.root);
        startupWarning = std::move(workspace.warning);
        // Development-only runtime path for the locally built UCRT CLI; no system PATH is changed.
        const fs::path runtime = L"C:/msys64/ucrt64/bin";
        if (!packaged && !toolRoot.empty() && fs::exists(cliPath()) && fs::is_directory(runtime)) {
            DWORD size = GetEnvironmentVariableW(L"PATH", nullptr, 0); std::wstring oldPath(size, L'\0');
            if (size && GetEnvironmentVariableW(L"PATH", oldPath.data(), size)) { oldPath.resize(wcslen(oldPath.c_str())); auto value = runtime.wstring() + L";" + oldPath; SetEnvironmentVariableW(L"PATH", value.c_str()); }
        }
        if (!toolRoot.empty()) {
            if (!root.empty()) load();
        }
        window = Window(); window.Title(appText("windows.main.retro_canvas_command_center_development_preview"));
        // Match the reference window in effective pixels while fitting smaller displays.
        HWND hwnd{}; check_hresult(window.as<IWindowNative>()->get_WindowHandle(&hwnd));
        const auto dpi = GetDpiForWindow(hwnd);
        auto appWindow = window.AppWindow();
        auto display = Microsoft::UI::Windowing::DisplayArea::GetFromWindowId(appWindow.Id(), Microsoft::UI::Windowing::DisplayAreaFallback::Nearest);
        auto workArea = display.WorkArea();
        appWindow.Resize({std::min(MulDiv(1055, dpi, 96), workArea.Width), std::min(MulDiv(750, dpi, 96), workArea.Height)});
        navigation = NavigationView();
        navigation.PaneDisplayMode(NavigationViewPaneDisplayMode::Auto);
        navigation.OpenPaneLength(260); navigation.IsBackButtonVisible(NavigationViewBackButtonVisible::Collapsed);
        navigation.IsSettingsVisible(false); navigation.AlwaysShowHeader(false);
        Grid sidebarHeader; sidebarHeader.Margin(Thickness{4,0,4,8});
        ColumnDefinition sidebarTitleColumn, sidebarRefreshColumn;
        sidebarTitleColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        sidebarRefreshColumn.Width(GridLengthHelper::Auto());
        sidebarHeader.ColumnDefinitions().Append(sidebarTitleColumn); sidebarHeader.ColumnDefinitions().Append(sidebarRefreshColumn);
        auto sidebarTitle = label(appText("ui.games"), 12); sidebarTitle.Margin(Thickness{12,0,0,0}); sidebarTitle.VerticalAlignment(VerticalAlignment::Center);
        sidebarTitle.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); sidebarHeader.Children().Append(sidebarTitle);
        Button refresh; refresh.Content(SymbolIcon(Symbol::Refresh)); refresh.Style(Resources().Lookup(box_value(L"SubtleButtonStyle")).as<Style>());
        refresh.IsEnabled(!root.empty()); refresh.Click([this](auto&&, auto&&) { refreshGames(); });
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(refresh, appText("ui.refresh_games"));
        ToolTipService::SetToolTip(refresh, box_value(appText("ui.refresh_games")));
        Grid::SetColumn(refresh, 1); sidebarHeader.Children().Append(refresh); navigation.PaneHeader(sidebarHeader);
        filter = ComboBox(); filter.Items().Append(box_value(appText("ui.all_systems"))); filter.Items().Append(box_value(L"GBA")); filter.Items().Append(box_value(L"SNES")); filter.SelectedIndex(0);
        filter.MinWidth(160); filter.HorizontalAlignment(HorizontalAlignment::Left);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(filter, appText("windows.main.filter_games_by_system"));
        filter.SelectionChanged([this](auto&&,auto&&){ showGames(); });
        auto updatePane = [this, sidebarTitle](bool open) {
            sidebarTitle.Visibility(open ? Visibility::Visible : Visibility::Collapsed);
            filter.Visibility(open ? Visibility::Visible : Visibility::Collapsed);
            for (auto const& entry : navigation.MenuItems()) {
                auto item = entry.try_as<NavigationViewItem>();
                auto name = item ? item.Content().try_as<TextBlock>() : nullptr;
                if (name) name.Visibility(open ? Visibility::Visible : Visibility::Collapsed);
            }
        };
        navigation.PaneOpened([updatePane](auto&&,auto&&){ updatePane(true); });
        navigation.PaneClosed([updatePane](auto&&,auto&&){ updatePane(false); });
        navigation.SelectionChanged([this](NavigationView const&, NavigationViewSelectionChangedEventArgs const& args) {
            if (updatingNavigation) return;
            auto item = args.SelectedItem().try_as<NavigationViewItem>();
            if (!item || !item.Tag()) return;
            auto index = unbox_value<uint32_t>(item.Tag());
            if (index < games.size() && selected != index) { selected = index; showGame(); }
        });
        FontIcon systemsIcon; systemsIcon.Glyph(L"\uE71D");
        NavigationViewItem systems; systems.Icon(systemsIcon); systems.Content(filter); systems.SelectsOnInvoked(false);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(systems, appText("windows.main.filter_games_by_system"));
        ToolTipService::SetToolTip(systems, box_value(appText("windows.main.filter_games_by_system")));
        navigation.FooterMenuItems().Append(systems);
        NavigationViewItem settings; settings.Content(box_value(appText("ui.settings_2"))); settings.Icon(SymbolIcon(Symbol::Setting)); settings.SelectsOnInvoked(false);
        navigation.FooterMenuItems().Append(settings);
        navigation.ItemInvoked([this, settings, systems](NavigationView const&, NavigationViewItemInvokedEventArgs const& args) {
            if (args.InvokedItemContainer() == settings) showSettings();
            else if (args.InvokedItemContainer() == systems && !navigation.IsPaneOpen()) navigation.IsPaneOpen(true);
        });
        auto pane = ScrollViewer(); content = StackPanel(); content.Padding(Thickness{32,16,32,28}); content.Spacing(16); pane.Content(content); navigation.Content(pane);
        Grid layout; RowDefinition titleRow, contentRow; titleRow.Height(GridLengthHelper::Auto()); contentRow.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        layout.RowDefinitions().Append(titleRow); layout.RowDefinitions().Append(contentRow);
        Grid::SetRow(navigation, 1); layout.Children().Append(navigation);
        if (Microsoft::UI::Windowing::AppWindowTitleBar::IsCustomizationSupported()) {
            TitleBar title; title.Title(appText("windows.app_title")); title.IsPaneToggleButtonVisible(true); title.Height(48);
            title.PaneToggleRequested([this](auto&&, auto&&) { navigation.IsPaneOpen(!navigation.IsPaneOpen()); });
            navigation.IsPaneToggleButtonVisible(false); layout.Children().Append(title);
            window.ExtendsContentIntoTitleBar(true); window.SystemBackdrop(MicaBackdrop()); window.Content(layout); window.SetTitleBar(title);
            window.AppWindow().TitleBar().PreferredHeightOption(Microsoft::UI::Windowing::TitleBarHeightOption::Tall);
        } else {
            navigation.IsPaneToggleButtonVisible(true); window.Content(layout);
        }
        showGames(); showGame(); window.Activate();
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
        } catch (const std::exception& e) {
            OutputDebugStringA(e.what());
            MessageBoxW(nullptr, L"The localization catalog could not be loaded. Reinstall the app or check the development workspace.", L"Retro Canvas", MB_ICONERROR);
            return 1;
        }
        auto hr = initializeWindowsAppRuntime();
        if (FAILED(hr)) { const auto message = appText("windows.bootstrap.runtime_missing"); const auto title = appText("windows.app_name"); MessageBoxW(nullptr, message.c_str(), title.c_str(), MB_ICONERROR); return int(hr); }
        Application::Start([](auto&&){ make<App>(); });
        MddBootstrapShutdown();
    } catch (hresult_error const& e) {
        const auto title = catalog.is_object() ? appText("windows.app_name") : std::wstring(L"Retro Canvas");
        MessageBoxW(nullptr, e.message().c_str(), title.c_str(), MB_ICONERROR); return int(e.code());
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what());
        const auto title = catalog.is_object() ? appText("windows.app_name") : std::wstring(L"Retro Canvas");
        const auto message = catalog.is_object() ? displayError(e) : std::wstring(L"Retro Canvas could not start.");
        MessageBoxW(nullptr, message.c_str(), title.c_str(), MB_ICONERROR); return 1;
    }
    return 0;
}
