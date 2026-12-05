#define NOMINMAX
#include <windows.h>
#include <appmodel.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <microsoft.ui.xaml.window.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <thread>
#include "runtime_diagnostics.hpp"
#include "session_dialog.hpp"
#include "workspace_watch.hpp"
#include "game_preferences.hpp"
#include "app_settings.hpp"
#include "settings_dialog.hpp"
#include "workspace_create.hpp"
#include "workspace_startup.hpp"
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

struct Game {
    std::wstring id, title, initials, system;
    fs::path layout, sample;
    nlohmann::json warnings;
    std::vector<std::string> missingFiles;
    bool workshopReady, gameTesting;
};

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
    nlohmann::json strings = nlohmann::json::object();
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
        if (!size) throw std::runtime_error("Required Windows environment path is unavailable.");
        std::wstring value(size, L'\0');
        if (!GetEnvironmentVariableW(name, value.data(), size)) throw std::runtime_error("Cannot read Windows environment path.");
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
    static bool validWorkspace(const fs::path& path) {
        return validDesignerWorkspace(path);
    }
    void chooseRom() {
        if (games.empty()) return;
        wchar_t filename[32768]{};
        OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = GetActiveWindow();
        dialog.lpstrFilter = L"ROM files (*.gba;*.sfc;*.smc)\0*.gba;*.sfc;*.smc\0All files (*.*)\0*.*\0\0";
        dialog.lpstrFile = filename; dialog.nMaxFile = static_cast<DWORD>(std::size(filename));
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; dialog.lpstrTitle = L"Choose a ROM for the selected game";
        if (!GetOpenFileNameW(&dialog)) return;
        const fs::path rom = filename, workspace = root, cli = cliPath();
        auto gameId = games[selected].id; auto gameTitle = games[selected].title; auto weak = get_weak(); auto dispatcher = window.DispatcherQueue();
        status.Text(L"Checking ROM hash…");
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
                    if (!self->games.empty() && self->games[self->selected].id == gameId && self->status) self->status.Text(L"ROM was not changed.");
                    MessageBoxW(GetActiveWindow(), L"The ROM could not be verified for the selected game. The saved settings were not changed.", L"Retro Canvas", MB_OK | MB_ICONWARNING); return;
                }
                try {
                    auto file = preferencesFile(); auto existing = readGamePreferences(file); auto id = to_string(gameId);
                    std::optional<fs::path> save; int scale = 2;
                    if (existing.contains(id)) { auto const& value = existing[id]; scale = value.at("scale").get<int>(); if (value.contains("save") && value["save"].is_string()) save = fs::u8path(value["save"].get<std::string>()); }
                    saveGamePreference(file, id, {rom, save, scale});
                    if (!self->games.empty() && self->games[self->selected].id == gameId) { self->refreshGamePreferences(); self->status.Text(L"ROM verified and saved for " + gameTitle + L"."); }
                } catch (const std::exception& e) { auto message = L"Could not save game settings: " + wide(e.what()); MessageBoxW(GetActiveWindow(), message.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR); }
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
            if (!pref) { preferenceSummary.Text(L"No ROM selected. Choose a ROM to configure this game."); gameScale.SelectedIndex(-1); return; }
            preferenceSummary.Text(L"ROM: " + pref->rom.wstring() + L"\nSave: " + (pref->save ? pref->save->wstring() : L"None"));
            if (gameScale.SelectedIndex() != pref->scale - 1) gameScale.SelectedIndex(pref->scale - 1);
        } catch (const std::exception& e) {
            preferenceSummary.Text(L"Cannot read game settings: " + wide(e.what()));
            gameScale.IsEnabled(false); chooseSaveButton.IsEnabled(false); clearSaveButton.IsEnabled(false);
        }
    }
    void chooseSave() {
        try {
            auto pref = currentGamePreference(); if (!pref) return;
            wchar_t filename[32768]{}; OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = GetActiveWindow();
            dialog.lpstrFilter = L"Save files (*.srm;*.sav)\0*.srm;*.sav\0All files (*.*)\0*.*\0\0";
            dialog.lpstrFile = filename; dialog.nMaxFile = static_cast<DWORD>(std::size(filename));
            dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; dialog.lpstrTitle = L"Choose a save for the selected game";
            if (!GetOpenFileNameW(&dialog)) return;
            pref->save = fs::path(filename); saveGamePreference(preferencesFile(), to_string(games[selected].id), *pref);
            refreshGamePreferences(); status.Text(L"Save selected. Game testing uses a copy.");
        } catch (const std::exception& e) { auto message = L"Could not save game settings: " + wide(e.what()); MessageBoxW(GetActiveWindow(), message.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR); }
    }
    void clearSave() {
        try { auto pref = currentGamePreference(); if (!pref) return; pref->save.reset(); saveGamePreference(preferencesFile(), to_string(games[selected].id), *pref); refreshGamePreferences(); status.Text(L"Save selection cleared."); }
        catch (const std::exception& e) { auto message = L"Could not save game settings: " + wide(e.what()); MessageBoxW(GetActiveWindow(), message.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR); }
    }
    void changeGameScale(int scale) {
        if (scale < 1 || scale > 6) return;
        try { auto pref = currentGamePreference(); if (!pref || pref->scale == scale) return; pref->scale = scale; saveGamePreference(preferencesFile(), to_string(games[selected].id), *pref); status.Text(L"Game scale saved."); }
        catch (const std::exception& e) { auto message = L"Could not save game scale: " + wide(e.what()); MessageBoxW(GetActiveWindow(), message.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR); refreshGamePreferences(); }
    }
    void launchGame() {
        if (games.empty()) return;
        if (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT) { status.Text(L"A game test is already running."); return; }
        if (gameSession) { CloseHandle(gameSession); gameSession = nullptr; }
        if (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) { status.Text(L"Close Workshop before starting a game test."); return; }
        try {
            const auto current = readSelectedCatalog();
            if (current.layout != games[selected].layout || !current.gameTesting)
                throw std::runtime_error("Game test prerequisites are unavailable. Check the game files and refresh the catalog.");
            const auto pref = currentGamePreference();
            if (!pref || !fs::is_regular_file(pref->rom)) throw std::runtime_error("Choose a valid ROM first.");
            if (pref->save && !fs::is_regular_file(*pref->save)) throw std::runtime_error("The selected save file is unavailable.");
            const auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
            const auto retroarch = fs::u8path(settings.at("retroarch").get<std::string>());
            const auto cores = fs::u8path(settings.at("retroarch_cores").get<std::string>());
            const auto sessions = fs::u8path(settings.at("test_sessions").get<std::string>());
            const auto cli = cliPath();
            if (!fs::is_regular_file(cli)) throw std::runtime_error("The development CLI is unavailable.");
            const RuntimePaths paths{cli, cli.parent_path() / L"retro-canvas.exe", retroarch, cores, current.layout.parent_path() / L"profile.json", sessions};
            const auto issues = checkGameRuntime(paths);
            if (!issues.empty()) throw std::runtime_error(to_string(hstring(runtimeMessage(issues.front()))));
            std::vector<std::wstring> args = {L"--workspace", root.wstring(), L"game", L"windows", pref->rom.wstring(), L"--expected", games[selected].id,
                L"--retroarch", retroarch.wstring(), L"--cores", cores.wstring(), L"--sessions", sessions.wstring(),
                L"--game-scale", std::to_wstring(pref->scale), L"--experimental", L"--events-json"};
            if (pref->save) { args.push_back(L"--save"); args.push_back(pref->save->wstring()); }
            std::wstring command = quoteArg(cli.wstring()); for (const auto& arg : args) command += L" " + quoteArg(arg);
            SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE}; HANDLE reader = nullptr, writer = nullptr;
            if (!CreatePipe(&reader, &writer, &security, 0)) throw std::runtime_error("Cannot create session output pipe.");
            if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)) { CloseHandle(reader); CloseHandle(writer); throw std::runtime_error("Cannot configure session output pipe."); }
            STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = writer; si.hStdError = writer; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
            PROCESS_INFORMATION pi{}; const bool started = CreateProcessW(cli.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, root.c_str(), &si, &pi) != FALSE;
            CloseHandle(writer);
            if (!started) { CloseHandle(reader); throw std::runtime_error("Could not start the game test."); }
            CloseHandle(pi.hThread); gameSession = pi.hProcess; gameSessionTitle = games[selected].title;
            HANDLE monitor = nullptr;
            if (!DuplicateHandle(GetCurrentProcess(), gameSession, GetCurrentProcess(), &monitor, SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0)) {
                CloseHandle(reader); status.Text(L"Game test started, but its progress cannot be displayed."); return;
            }
            const auto generation = ++gameSessionGeneration; auto weak = get_weak(); auto dispatcher = window.DispatcherQueue();
            status.Text(L"Starting game test: " + gameSessionTitle);
            std::thread([weak, dispatcher, generation, monitor, reader] {
                std::string pending, detail; bool startedEvent = false; char chunk[2048]; DWORD count = 0;
                auto processLine = [&](const std::string& line) {
                    try {
                        auto event = nlohmann::json::parse(line);
                        if (!event.is_object() || event.value("version", 0) != 1) return;
                        auto kind = event.value("event", std::string());
                        if (kind == "session_started") {
                            startedEvent = true;
                            dispatcher.TryEnqueue([weak, generation] { if (auto self = weak.get(); self && self->gameSessionGeneration == generation && self->status) self->status.Text(L"Game test running. Close the game or panel to end it."); });
                        } else if (kind == "error" && event.contains("detail") && event["detail"].is_string()) detail = event["detail"].get<std::string>();
                    } catch (...) { }
                };
                while (ReadFile(reader, chunk, sizeof(chunk), &count, nullptr) && count) {
                    pending.append(chunk, count);
                    size_t end;
                    while ((end = pending.find('\n')) != std::string::npos) { processLine(pending.substr(0, end)); pending.erase(0, end + 1); }
                    if (pending.size() > 65536) pending.clear();
                }
                if (!pending.empty()) processLine(pending);
                CloseHandle(reader); WaitForSingleObject(monitor, INFINITE); DWORD code = 1; GetExitCodeProcess(monitor, &code); CloseHandle(monitor);
                dispatcher.TryEnqueue([weak, generation, code, startedEvent, detail] {
                    auto self = weak.get(); if (!self || self->gameSessionGeneration != generation || !self->status) return;
                    if (code == 0 && startedEvent) self->status.Text(L"Game test completed.");
                    else self->status.Text(L"Game test failed." + (detail.empty() ? std::wstring() : L" " + wide(detail)));
                });
            }).detach();
        } catch (const std::exception& e) { status.Text(L"Could not start game test: " + wide(e.what())); }
    }
    static void openFiles(const Game& game) {
        const TASKDIALOG_BUTTON choices[] = {{100, L"Game folder\nLayouts, components, and images"}, {101, L"Layout\nOpen layout.json"}, {102, L"Components\nOpen components.json"}, {103, L"Sample data\nOpen Workshop sample data"}};
        TASKDIALOGCONFIG config{}; config.cbSize = sizeof(config); config.hwndParent = GetActiveWindow();
        config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
        config.dwCommonButtons = TDCBF_CLOSE_BUTTON; config.pszWindowTitle = L"Retro Canvas Command Center";
        config.pszMainInstruction = L"Open files"; config.pszContent = game.title.c_str(); config.cButtons = static_cast<UINT>(std::size(choices)); config.pButtons = choices;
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
            MessageBoxW(config.hwndParent, L"Windows could not open the selected file or folder.", L"Retro Canvas", MB_OK | MB_ICONERROR);
    }
    static fs::path executableDirectory() {
        std::vector<wchar_t> path(32768); DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!size || size >= path.size()) throw std::runtime_error("Cannot locate the application directory.");
        return fs::path(std::wstring(path.data(), size)).parent_path();
    }
    fs::path cliPath() const { return packaged ? toolRoot / L"bin/retro-canvas-cli.exe" : toolRoot / L"build/native/retro-canvas-cli.exe"; }
    std::string packagedContentId() const {
        std::string content, extra;
        std::ifstream input(toolRoot / L"WorkspaceContentID.txt", std::ios::binary);
        if (!(input >> content) || (input >> extra) || content.size() != 64 ||
            content.find_first_not_of("0123456789abcdef") != std::string::npos)
            throw std::runtime_error("The packaged workspace content identifier is missing or invalid.");
        return content;
    }
    WorkspaceTemplate workspaceTemplate() const {
        if (packaged) return WorkspaceTemplate(toolRoot / L"workspace-template.zip", packagedContentId());
        return WorkspaceTemplate(toolRoot);
    }
    void offerWorkspaceUpdate(const fs::path& workspace) {
        if (!packaged) return;
        const auto content = packagedContentId();
        if (!workspaceUpdateAvailableForContent(content, workspace)) return;
        const auto message = L"Updated workspace content is available for:\n\n" + workspace.wstring() +
            L"\n\nUpdating replaces the profile and workshop folders. Their current contents will be saved in .retro-canvas-backups. Other files, including projects, sessions and screenshots, are kept.\n\nUpdate now?";
        if (MessageBoxW(GetActiveWindow(), message.c_str(), L"Update workspace?", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            dismissWorkspaceUpdate(content, workspace);
            return;
        }
        if ((workshop && WaitForSingleObject(workshop, 0) != WAIT_OBJECT_0) ||
            (gameSession && WaitForSingleObject(gameSession, 0) != WAIT_OBJECT_0))
            throw std::runtime_error("Close Workshop and game tests before updating the workspace.");
        auto source = workspaceTemplate();
        updateDesignerWorkspace(source.path(), workspace);
        DeleteFileW((workspace / L".retro-canvas-dismissed-update.json").c_str());
    }
    static fs::path findWorkspace() {
        std::vector<wchar_t> path(32768); DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (size && size < path.size()) {
            auto candidate = fs::path(std::wstring(path.data(), size)).parent_path();
            while (!candidate.empty()) { if (validWorkspace(candidate)) return candidate; auto parent = candidate.parent_path(); if (parent == candidate) break; candidate = std::move(parent); }
        }
        std::error_code ec; auto current = fs::current_path(ec);
        if (!ec && validWorkspace(current)) return current;
        return {};
    }
    std::wstring text(const char* key, const wchar_t* fallback) const {
        auto it = strings.find(key);
        return it != strings.end() && it->is_string() ? wide(it->get<std::string>()) : fallback;
    }
    std::wstring runtimeMessage(const RuntimeIssue& issue) const {
        auto message = text(issue.messageKey.c_str(), wide(issue.messageKey).c_str());
        for (const auto& [key, value] : issue.parameters) {
            const auto placeholder = L"{" + wide(key) + L"}";
            const auto replacement = wide(value);
            size_t offset = 0;
            while ((offset = message.find(placeholder, offset)) != std::wstring::npos) {
                message.replace(offset, placeholder.size(), replacement);
                offset += replacement.size();
            }
        }
        return message;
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
            std::wstring result = L"Validation unavailable. Check the CLI and its dependencies.";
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
                        if (!report.is_object() || !report.contains("ok") || !report["ok"].is_boolean() || !report.contains("layouts") || !report["layouts"].is_array()) throw std::runtime_error("Invalid validation report");
                        if (code == 0 && report["ok"].get<bool>()) result = L"Layout valid";
                        else if (code <= 2 && !report["ok"].get<bool>()) {
                            result = L"Layout issues found";
                            for (auto const& layout : report["layouts"]) {
                                if (layout.contains("error") && layout["error"].is_string()) result += L"\n" + wide(layout["error"].get<std::string>());
                                if (!layout.contains("issues") || !layout["issues"].is_array()) continue;
                                for (auto const& issue : layout["issues"]) {
                                    if (issue.value("kind", std::string{}) == "invalid_layout" && issue.contains("path") && issue["path"].is_string() && issue.contains("message") && issue["message"].is_string()) {
                                        result += L"\n" + wide(issue["path"].get<std::string>()) + L": " + wide(issue["message"].get<std::string>());
                                    }
                                    else if (issue.contains("component") && issue["component"].is_string()) result += L"\nOutside canvas: " + wide(issue["component"].get<std::string>());
                                    else if (issue.contains("components") && issue["components"].is_array()) {
                                        result += L"\nOverlap: "; bool first = true;
                                        for (auto const& name : issue["components"]) if (name.is_string()) { if (!first) result += L" + "; result += wide(name.get<std::string>()); first = false; }
                                    }
                                }
                            }
                        }
                    } catch (...) { }
                }
                CloseHandle(reader);
            }
            dispatcher.TryEnqueue([weak, generation, result] {
                if (auto self = weak.get(); self && self->validationGeneration == generation && self->validation && self->validationWarning) {
                    if (result == L"Layout valid") { self->validationWarning.Visibility(Visibility::Collapsed); return; }
                    const bool issues = result.rfind(L"Layout issues found", 0) == 0;
                    const auto newline = result.find(L'\n');
                    StackPanel header; header.Orientation(Orientation::Horizontal); header.Spacing(8);
                    SymbolIcon icon(Symbol::Important); header.Children().Append(icon);
                    header.Children().Append(label(issues ? self->text("ui.layout_issues_found", L"Layout issues found") : self->text("ui.validation_unavailable", L"Layout validation unavailable"), 13));
                    self->validationWarning.Header(header);
                    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(self->validationWarning, issues ? self->text("ui.layout_issues_found", L"Layout issues found") : self->text("ui.validation_unavailable", L"Layout validation unavailable"));
                    self->validation.Text(issues && newline != std::wstring::npos ? result.substr(newline + 1) : result);
                    self->validationWarning.Visibility(Visibility::Visible);
                }
            });
        }).detach();
    }
    std::vector<Game> readCatalog(const std::wstring& game = {}) const {
        const auto cli = cliPath();
        auto cmd = quoteArg(cli.wstring()) + L" --workspace " + quoteArg(root.wstring()) + L" catalog --json";
        if (!game.empty()) cmd += L" --game " + quoteArg(game);
        SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE reader = nullptr, writer = nullptr;
        if (!CreatePipe(&reader, &writer, &security, 0)) throw std::runtime_error("Could not read the CLI output.");
        if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)) {
            CloseHandle(reader); CloseHandle(writer); throw std::runtime_error("Could not set up the CLI output.");
        }
        STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = writer; si.hStdError = writer; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        PROCESS_INFORMATION pi{};
        const bool started = CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                           nullptr, root.c_str(), &si, &pi) != FALSE;
        CloseHandle(writer);
        if (!started) { CloseHandle(reader); throw std::runtime_error("Could not start the catalog CLI. Rebuild the native tools."); }
        CloseHandle(pi.hThread);
        std::string output; char chunk[4096]; DWORD count = 0;
        while (ReadFile(reader, chunk, sizeof(chunk), &count, nullptr) && count) output.append(chunk, count);
        CloseHandle(reader);
        DWORD code = 1;
        WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess);
        if (code != 0) throw std::runtime_error(output.empty() ? "Could not load the game catalog." : output);
        const auto report = nlohmann::json::parse(output);
        const auto& entries = report.at("games");
        if (report.at("version") != 1 || !entries.is_array()) throw std::runtime_error("Invalid game catalog.");
        std::vector<Game> result;
        for (const auto& entry : entries) {
            auto layout = entry.at("layout").is_null() ? fs::path{} : root / L"profile" / fs::u8path(entry.at("layout").get<std::string>());
            auto sample = entry.at("sample").is_null() ? fs::path{} : root / fs::u8path(entry.at("sample").get<std::string>());
            auto initials = entry.at("initials").is_null() ? L"RC" : wide(entry.at("initials").get<std::string>());
            const auto& warnings = entry.at("warnings");
            if (!warnings.is_array() || !std::all_of(warnings.begin(), warnings.end(), [](const nlohmann::json& warning) {
                    return warning.contains("code") && warning.at("code").is_string() &&
                           warning.contains("path") && warning.at("path").is_string();
                })) throw std::runtime_error("Invalid game catalog warnings.");
            result.push_back({wide(entry.at("id").get<std::string>()), wide(entry.at("title").get<std::string>()),
                              initials, wide(entry.at("system").get<std::string>()), std::move(layout), std::move(sample),
                              warnings, entry.at("missing_files").get<std::vector<std::string>>(), entry.at("workshop_ready").get<bool>(),
                              entry.at("windows_game_test").get<bool>() && entry.at("live_assets_ready").get<bool>()});
        }
        return result;
    }
    Game readSelectedCatalog() {
        auto& listed = games[selected];
        auto current = readCatalog(listed.id);
        if (current.size() != 1 || current.front().id != listed.id)
            throw std::runtime_error("Invalid selected game in the catalog.");
        const bool markerChanged = listed.warnings.empty() != current.front().warnings.empty();
        // Keep only the fresh warnings; indexed layout and other list metadata still come from a full refresh.
        listed.warnings = current.front().warnings;
        listed.missingFiles = current.front().missingFiles;
        if (markerChanged) {
            for (const auto& entry : navigation.MenuItems()) {
                auto item = entry.try_as<NavigationViewItem>();
                if (item && item.Tag() && unbox_value<uint32_t>(item.Tag()) == selected) {
                    updateGameRow(item, listed);
                    break;
                }
            }
        }
        return std::move(current.front());
    }
    std::wstring catalogError;
    void load() {
        catalogError.clear();
        try { games = readCatalog(); }
        catch (const std::exception& e) { games.clear(); catalogError = L"Could not load the game catalog: " + wide(e.what()); }
        std::sort(games.begin(), games.end(), [](auto const& a, auto const& b) { return a.title < b.title; });
        selected = 0;
    }
    void launch() {
        if (games.empty()) return;
        if (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT) { status.Text(L"Close the game test before opening Workshop."); return; }
        if (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) { status.Text(L"A Workshop is already open. Close it before opening another."); return; }
        try {
            const auto current = readSelectedCatalog();
            if (current.layout != games[selected].layout || !current.workshopReady)
                throw std::runtime_error("Workshop resources are unavailable. Check the game files and refresh the catalog.");
        } catch (const std::exception& e) { status.Text(wide(e.what())); return; }
        if (workshop) { CloseHandle(workshop); workshop = nullptr; }
        auto cli = cliPath();
        if (!fs::exists(cli)) { status.Text(L"Workshop CLI not found. Build the Windows CLI first."); return; }
        std::wstring cmd = L"\"" + cli.wstring() + L"\" --workspace \"" + root.wstring() + L"\" workshop " + games[selected].id + L" --scale " + std::to_wstring(workshopScale);
        STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
        if (!CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, root.c_str(), &si, &pi)) { status.Text(L"Could not start Workshop."); return; }
        CloseHandle(pi.hThread); workshop = pi.hProcess; workshopTitle = games[selected].title;
        status.Text(L"Starting Workshop: " + workshopTitle);
        HANDLE waitHandle = nullptr; auto generation = ++workshopGeneration;
        if (DuplicateHandle(GetCurrentProcess(), workshop, GetCurrentProcess(), &waitHandle, SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0)) {
            auto weak = get_weak(); auto dispatcher = window.DispatcherQueue();
            std::thread([weak, dispatcher, generation, waitHandle] {
                WaitForSingleObject(waitHandle, INFINITE); DWORD code = 1; GetExitCodeProcess(waitHandle, &code); CloseHandle(waitHandle);
                dispatcher.TryEnqueue([weak, generation, code] {
                    if (auto self = weak.get(); self && self->workshopGeneration == generation && self->status)
                        self->status.Text(code == 0 ? L"Workshop closed." : L"Workshop failed. Check the CLI and its dependencies.");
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
            const std::wstring emptyMessage = root.empty() ? (packaged ? L"No workspace selected. Open Settings to create or select a workspace." : L"No workspace found. This development build needs the Retro Canvas repository.")
                                                           : L"No games are registered in this workspace.";
            content.Children().Append(label(!catalogError.empty() ? catalogError : (!startupWarning.empty() ? startupWarning : emptyMessage), 18));

            return;
        }
        auto g = games[selected];
        std::wstring selectedError;
        if (!g.layout.empty()) {
            try {
                auto current = readSelectedCatalog();
                if (current.layout != g.layout)
                    throw std::runtime_error("The indexed layout changed. Refresh games to continue.");
                g = std::move(current);
            } catch (const std::exception& e) {
                selectedError = wide(e.what()); g.workshopReady = false; g.gameTesting = false;
            }
        }
        Grid heading; heading.ColumnSpacing(16); ColumnDefinition titleColumn, systemColumn;
        titleColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); systemColumn.Width(GridLengthHelper::Auto());
        heading.ColumnDefinitions().Append(titleColumn); heading.ColumnDefinitions().Append(systemColumn);
        auto title = label(g.title, 32); title.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); heading.Children().Append(title);
        auto system = label(g.system, 14); system.VerticalAlignment(VerticalAlignment::Center); Grid::SetColumn(system, 1); heading.Children().Append(system); content.Children().Append(heading);
        content.Children().Append(label(text("ui.design_preview_and_validate_this_games_panel", L"Design, preview, and validate this game's panel."), 16));

        gameAttention = InfoBar();
        gameAttention.Title(text("ui.some_features_need_attention", L"Some features need attention"));
        gameAttention.Severity(InfoBarSeverity::Warning);
        gameAttention.IsClosable(false);
        gameAttention.CornerRadius(CornerRadius{10,10,10,10});
        StackPanel attentionBody; attentionBody.Spacing(8); attentionBody.Padding(Thickness{0,0,0,12});
        gameAttentionMessage = label(L"", 14);
        attentionBody.Children().Append(gameAttentionMessage);
        StackPanel attentionActions; attentionActions.Orientation(Orientation::Horizontal); attentionActions.Spacing(8);
        gameAttentionSettings = button(text("ui.settings", L"Settings\u2026"));
        gameAttentionSettings.Click([this](auto&&, auto&&) { showSettings(); });
        attentionActions.Children().Append(gameAttentionSettings);
        if (!g.layout.empty()) {
            auto recheck = button(text("ui.recheck", L"Recheck"));
            recheck.Click([this](auto&&, auto&&) { showGame(); });
            attentionActions.Children().Append(recheck);
        }
        attentionBody.Children().Append(attentionActions);
        gameAttention.Content(attentionBody);
        content.Children().Append(gameAttention);
        const bool gameTesting = updateGameAttention(games[selected], g.gameTesting, selectedError);
        if (!selectedError.empty() || g.layout.empty()) return;
        auto card = StackPanel(); card.Spacing(10); card.Padding(Thickness{24,24,24,24});
        card.Children().Append(label(text("ui.workshop", L"WORKSHOP"), 13)); card.Children().Append(label(text("ui.preview_your_layout", L"Preview your layout"), 22));
        card.Children().Append(label(text("ui.preview_the_panel_with_simulated_data_saved_changes_appear_a", L"Preview the panel with simulated data. Saved changes appear automatically.")));
        auto run = button(text("ui.open_workshop", L"Open Workshop")); run.Style(Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>()); run.Click([this](auto&&, auto&&){ launch(); });
        run.IsEnabled(g.workshopReady);
        auto scales = ComboBox(); for (int i=1; i<=6; ++i) scales.Items().Append(box_value(std::to_wstring(i) + L"×"));
        scales.SelectedIndex(workshopScale - 1); scales.SelectionChanged([this](auto&& sender, auto&&){ workshopScale = sender.template as<ComboBox>().SelectedIndex() + 1; });
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(scales, L"Workshop scale");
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
                Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(image, L"Decorative canvas illustration for " + g.title);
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
        retryValidation = button(L"Retry validation"); retryValidation.Visibility(Visibility::Collapsed);
        retryValidation.Click([this](auto&&, auto&&) { validate(); }); monitorRow.Children().Append(retryValidation);
        content.Children().Append(monitorRow);
        content.Children().Append(label(text("ui.game_tools", L"Game tools"), 20));
        auto tiles = Grid(); tiles.ColumnSpacing(12); tiles.RowSpacing(12);
        ColumnDefinition firstColumn, secondColumn; firstColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); secondColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star)); tiles.ColumnDefinitions().Append(firstColumn); tiles.ColumnDefinitions().Append(secondColumn);
        for (int i=0; i<4; ++i) tiles.RowDefinitions().Append(RowDefinition());
        auto makeTile = [&](std::wstring const& heading, std::wstring const& detail, int column, int row) {
            StackPanel body; body.Spacing(4); auto name = label(heading, 16); name.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); body.Children().Append(name); body.Children().Append(label(detail, 12));
            Button tile; tile.Style(Resources().Lookup(box_value(L"SubtleButtonStyle")).as<Style>()); tile.Content(body); tile.HorizontalAlignment(HorizontalAlignment::Stretch); tile.HorizontalContentAlignment(HorizontalAlignment::Left); tile.Padding(Thickness{16,14,16,14}); tile.CornerRadius(CornerRadius{8,8,8,8});
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(tile, heading + L". " + detail);
            auto frame = cardSurface(); frame.Child(tile); Grid::SetColumn(frame, column); Grid::SetRow(frame, row); tiles.Children().Append(frame); return tile;
        };
        auto open = makeTile(L"Open files", L"Layout, components, images and sample data", 0, 0); auto game = g;
        open.Click([this](auto&&, auto&&) {
            try {
                const auto current = readSelectedCatalog();
                if (current.layout != games[selected].layout)
                    throw std::runtime_error("The indexed layout changed. Refresh games to continue.");
                openFiles(current);
            } catch (const std::exception& e) { status.Text(wide(e.what())); }
        });
        auto gameTile = makeTile(L"Test with game", L"Uses a copy of your game files", 1, 0);
        gameTile.IsEnabled(gameTesting); gameTile.Click([this](auto&&, auto&&){ launchGame(); });
        auto captureTile = makeTile(L"Capture console screens", L"Save both screens from the connected console", 0, 1);
        captureTile.Click([this](auto&&, auto&&) { captureConsole(); });
        auto sessionsTile = makeTile(L"Manage test sessions", L"Review and move saved sessions", 1, 1); sessionsTile.Click([this, game](auto&&, auto&&) { showSessions(game); });
        auto a = make_weak(open.Parent().as<Border>()), b = make_weak(gameTile.Parent().as<Border>()), c = make_weak(captureTile.Parent().as<Border>()), d = make_weak(sessionsTile.Parent().as<Border>()); auto second = make_weak(secondColumn);
        tiles.SizeChanged([a,b,c,d,second](auto&&, SizeChangedEventArgs const& e) {
            auto t0=a.get(), t1=b.get(), t2=c.get(), t3=d.get(); auto column = second.get(); if (!t0 || !t1 || !t2 || !t3 || !column) return;
            bool compact = e.NewSize().Width < 600;
            column.Width(GridLengthHelper::FromValueAndType(compact ? 0 : 1, compact ? GridUnitType::Pixel : GridUnitType::Star));
            Grid::SetColumn(t1, compact ? 0 : 1); Grid::SetRow(t1, compact ? 1 : 0);
            Grid::SetRow(t2, compact ? 2 : 1); Grid::SetColumn(t3, compact ? 0 : 1); Grid::SetRow(t3, compact ? 3 : 1);
        });
        content.Children().Append(tiles);
        status = label(!startupWarning.empty() ? startupWarning : (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT ? L"Game test running: " + gameSessionTitle : (workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT ? L"Workshop running: " + workshopTitle : L"Development preview")), 13); content.Children().Append(status);
        content.Children().Append(label(L"Game test files", 20));
        preferenceSummary = label(L"", 13); content.Children().Append(preferenceSummary);
        StackPanel fileActions; fileActions.Spacing(8);
        auto choose = button(L"Choose ROM…"); choose.Click([this](auto&&,auto&&){ chooseRom(); }); fileActions.Children().Append(choose);
        chooseSaveButton = button(L"Choose save…"); chooseSaveButton.Click([this](auto&&,auto&&){ chooseSave(); }); fileActions.Children().Append(chooseSaveButton);
        clearSaveButton = button(L"Remove save selection"); clearSaveButton.Click([this](auto&&,auto&&){ clearSave(); }); fileActions.Children().Append(clearSaveButton);
        content.Children().Append(fileActions);
        content.Children().Append(label(L"Game scale", 14));
        gameScale = ComboBox(); for (int i = 1; i <= 6; ++i) gameScale.Items().Append(box_value(std::to_wstring(i) + L"×"));
        gameScale.SelectionChanged([this](auto&& sender, auto&&) { changeGameScale(sender.template as<ComboBox>().SelectedIndex() + 1); });
        content.Children().Append(gameScale);
        content.Children().Append(label(L"Local game captures are not yet available."));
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
                                self->text("catalog.refresh_required", L"The indexed layout changed. Refresh games to continue.");
                            gameTile.IsEnabled(self->updateGameAttention(item, item.gameTesting, error));
                            if (sameLayout) self->validate();
                            else { ++self->validationGeneration; self->validationWarning.Visibility(Visibility::Collapsed); }
                        } catch (const std::exception& e) {
                            run.IsEnabled(false); gameTile.IsEnabled(false);
                            ++self->validationGeneration; self->validationWarning.Visibility(Visibility::Collapsed);
                            self->updateGameAttention(self->games[self->selected], false, wide(e.what()));
                        }
                    }
                    else { self->monitorStatus.Text(L"Automatic monitoring is unavailable. Retry validation after editing files."); self->monitorStatus.Visibility(Visibility::Visible); self->retryValidation.Visibility(Visibility::Visible); }
                }
            });
        });
        if (!watcher->available()) { monitorStatus.Text(L"Automatic monitoring is unavailable. Retry validation after editing files."); monitorStatus.Visibility(Visibility::Visible); retryValidation.Visibility(Visibility::Visible); }
        validate();
    }
    void captureConsole() {
        if (capturingConsole) { if (status) status.Text(L"Console capture is already running."); return; }
        const auto cli=cliPath(), workspace=root;
        if (!fs::is_regular_file(cli)) { if(status) status.Text(L"Console capture requires the Retro Canvas CLI."); return; }
        capturingConsole=true;
        if(status) status.Text(L"Capturing both console screens…");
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
            std::wstring message=L"Console capture failed. Check the SSH host, connection and OpenSSH client."; fs::path folder;
            try {
                const auto event=nlohmann::json::parse(output);
                if(exitCode==0 && event.value("version",0)==1 && event.value("event",std::string())=="capture_complete") {
                    const auto top=fs::u8path(event.at("top").get<std::string>()), bottom=fs::u8path(event.at("bottom").get<std::string>());
                    if(!fs::is_regular_file(top)||!fs::is_regular_file(bottom)||top.parent_path()!=bottom.parent_path()) throw std::runtime_error("Invalid capture result.");
                    folder=top.parent_path(); message=L"Console screenshots saved:\n\n"+top.wstring()+L"\n"+bottom.wstring()+L"\n\nOpen the screenshots folder?";
                } else if(event.value("event",std::string())=="error" && event.contains("detail") && event["detail"].is_string()) message=L"Console capture failed: "+wide(event["detail"].get<std::string>());
            } catch (...) { }
            dispatcher.TryEnqueue([weak,folder,message] {
                if(auto self=weak.get()) {
                    self->capturingConsole=false;
                    if(self->status) self->status.Text(folder.empty()?L"Console capture failed.":L"Console screenshots saved.");
                    const auto answer=MessageBoxW(GetActiveWindow(),message.c_str(),L"Console capture",folder.empty()?MB_OK|MB_ICONERROR:MB_YESNO|MB_ICONINFORMATION);
                    if(!folder.empty() && answer==IDYES) ShellExecuteW(GetActiveWindow(),L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                }
            });
        }).detach();
    }
    void showSessions(const Game& game) {
        try {
            auto settings = readAppSettings(settingsFile(), envPath(L"USERPROFILE"));
            auto folder = fs::u8path(settings.at("test_sessions").get<std::string>());
            auto weak = get_weak();
            showSessionDialog(window, folder, game.id, game.title, [weak] {
                auto self = weak.get();
                return !self || (self->gameSession && WaitForSingleObject(self->gameSession, 0) != WAIT_OBJECT_0);
            });
        } catch (const std::exception& e) {
            auto message = L"Could not list test sessions: " + wide(e.what());
            MessageBoxW(GetActiveWindow(), message.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR);
        }
    }
    void showSettings() {
        try {
            auto file = settingsFile();
            auto values = readAppSettings(file, envPath(L"USERPROFILE"));
            if (!fs::exists(file) && !root.empty()) values["workspace"] = to_string(root.wstring());
            showSettingsDialog(window, values, [this, file](const nlohmann::json& updated) {
                auto workspace = fs::u8path(updated.at("workspace").get<std::string>());
                if (!workspace.is_absolute()) throw std::runtime_error("Workspace must be an absolute path.");
                if (root != workspace && ((workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) ||
                    (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT)))
                    throw std::runtime_error("Close the Workshop and game test before changing workspace.");
                if (fs::is_directory(workspace)) {
                    if ((workshop && WaitForSingleObject(workshop, 0) == WAIT_TIMEOUT) ||
                        (gameSession && WaitForSingleObject(gameSession, 0) == WAIT_TIMEOUT)) {
                        if (fs::exists(workspace / L".retro-canvas-update.json"))
                            throw std::runtime_error("Close Workshop and game tests before recovering the workspace.");
                    } else recoverDesignerWorkspace(workspace);
                }
                if (!validWorkspace(workspace)) {
                    if (fs::exists(workspace)) throw std::runtime_error("The selected folder is not a workspace. Choose an existing workspace or a new folder path.");
                    const auto message = L"Create a new workspace at:\n\n" + workspace.wstring() +
                        L"\n\nGame profiles and Workshop sample data will be copied from the application template. Existing folders are never replaced.";
                    if (MessageBoxW(GetActiveWindow(), message.c_str(), L"Create workspace?", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
                        throw std::runtime_error("Workspace creation cancelled; settings were not saved.");
                    auto source = workspaceTemplate();
                    createDesignerWorkspace(source.path(), workspace);
                    if (!validWorkspace(workspace)) throw std::runtime_error("Created workspace could not be validated. Settings were not saved.");
                }
                offerWorkspaceUpdate(workspace);
                writeAppSettings(file, updated);
                const bool changed = root != workspace; startupWarning.clear();
                if (changed) { root = std::move(workspace); load(); showGames(); showGame(); }
                else showGame();
            });
        } catch (const std::exception& e) {
            auto message = L"Could not open settings: " + wide(e.what());
            MessageBoxW(GetActiveWindow(), message.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR);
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
            auto missing = text("catalog.missing_files", L"Missing file(s):");
            for (const auto& path : game.missingFiles) missing += L"\n" + wide(path);
            append(missing);
        }
        if (catalogIssue.empty() && !game.layout.empty() && !canTest)
            append(text("requirements.live_testing_is_not_available_for_this_game_yet", L"Live testing is not available for this game."));
        for (const auto& warning : game.warnings) {
            if (warning.at("code") == "missing_file") continue;
            const auto key = "catalog." + warning.at("code").get<std::string>();
            auto line = text(key.c_str(), L"Check {path}");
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
                auto line = text("errors.read_settings", L"Could not read settings: {error}");
                const auto pos = line.find(L"{error}");
                if (pos != std::wstring::npos) line.replace(pos, 7, wide(e.what()));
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
            description += L" - " + text("catalog.warning_title", L"Game files need attention");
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
        toolRoot = packaged ? appDirectory : findWorkspace();
        root = packaged ? fs::path{} : toolRoot;
        try {
            auto file = settingsFile();
            if (fs::exists(file)) {
                auto settings = readAppSettings(file, envPath(L"USERPROFILE"));
                auto configured = fs::u8path(settings.at("workspace").get<std::string>());
                try { if (fs::is_directory(configured)) recoverDesignerWorkspace(configured); }
                catch (const std::exception& e) { startupWarning = L"Could not recover the configured workspace: " + wide(e.what()); configured.clear(); }
                if (!configured.empty() && validWorkspace(configured)) root = std::move(configured);
                else if (startupWarning.empty()) startupWarning = packaged ? L"The configured workspace is unavailable. Open Settings to choose another folder." : L"The configured workspace is unavailable; the development workspace is being used. Open Settings to correct it.";
            } else if (packaged) {
                try { auto source = workspaceTemplate(); root = initializeFirstWorkspace(source.path(), windowsLocalAppDataFolder(), file, envPath(L"USERPROFILE")); }
                catch (const std::exception& e) { startupWarning = L"Could not set up the workspace: " + wide(e.what()) + L" Open Settings to choose or create a workspace."; }
            }
        } catch (...) { startupWarning = packaged ? L"Settings could not be read. Open Settings for details." : L"Settings could not be read; the development workspace is being used. Open Settings for details."; }
        if (!root.empty()) {
            try { offerWorkspaceUpdate(root); }
            catch (const std::exception& e) { startupWarning = L"Could not update workspace: " + wide(e.what()); }
        }
        // Development-only runtime path for the locally built UCRT CLI; no system PATH is changed.
        const fs::path runtime = L"C:/msys64/ucrt64/bin";
        if (!packaged && !toolRoot.empty() && fs::exists(cliPath()) && fs::is_directory(runtime)) {
            DWORD size = GetEnvironmentVariableW(L"PATH", nullptr, 0); std::wstring oldPath(size, L'\0');
            if (size && GetEnvironmentVariableW(L"PATH", oldPath.data(), size)) { oldPath.resize(wcslen(oldPath.c_str())); auto value = runtime.wstring() + L";" + oldPath; SetEnvironmentVariableW(L"PATH", value.c_str()); }
        }
        if (!toolRoot.empty()) {
            try { std::ifstream catalog(toolRoot / L"command-center/localization/en.json"); if (catalog) { auto parsed = nlohmann::json::parse(catalog); if (parsed.is_object()) strings = std::move(parsed); } } catch (...) { }
            if (!root.empty()) load();
        }
        window = Window(); window.Title(L"Retro Canvas Command Center — development preview");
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
        auto sidebarTitle = label(L"GAMES", 12); sidebarTitle.Margin(Thickness{12,0,0,0}); sidebarTitle.VerticalAlignment(VerticalAlignment::Center);
        sidebarTitle.FontWeight(Windows::UI::Text::FontWeights::SemiBold()); sidebarHeader.Children().Append(sidebarTitle);
        Button refresh; refresh.Content(SymbolIcon(Symbol::Refresh)); refresh.Style(Resources().Lookup(box_value(L"SubtleButtonStyle")).as<Style>());
        refresh.IsEnabled(!root.empty()); refresh.Click([this](auto&&, auto&&) { refreshGames(); });
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(refresh, L"Refresh games");
        ToolTipService::SetToolTip(refresh, box_value(L"Refresh games"));
        Grid::SetColumn(refresh, 1); sidebarHeader.Children().Append(refresh); navigation.PaneHeader(sidebarHeader);
        filter = ComboBox(); filter.Items().Append(box_value(L"All Systems")); filter.Items().Append(box_value(L"GBA")); filter.Items().Append(box_value(L"SNES")); filter.SelectedIndex(0);
        filter.MinWidth(160); filter.HorizontalAlignment(HorizontalAlignment::Left);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(filter, L"Filter games by system");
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
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(systems, L"Filter games by system");
        ToolTipService::SetToolTip(systems, box_value(L"Filter games by system"));
        navigation.FooterMenuItems().Append(systems);
        NavigationViewItem settings; settings.Content(box_value(L"Settings")); settings.Icon(SymbolIcon(Symbol::Setting)); settings.SelectsOnInvoked(false);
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
            TitleBar title; title.Title(L"Retro Canvas Command Center"); title.IsPaneToggleButtonVisible(true); title.Height(48);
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
        auto hr = initializeWindowsAppRuntime();
        if (FAILED(hr)) { MessageBoxW(nullptr, L"A compatible Windows App SDK 1.8 runtime is required. Install the full Retro Canvas package or the Windows App Runtime, then try again.", L"Retro Canvas", MB_ICONERROR); return int(hr); }
        Application::Start([](auto&&){ make<App>(); });
        MddBootstrapShutdown();
    } catch (hresult_error const& e) { MessageBoxW(nullptr,e.message().c_str(),L"Retro Canvas",MB_ICONERROR); return int(e.code()); }
    return 0;
}
