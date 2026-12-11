#define NOMINMAX
#include "../localized_error.hpp"
#include <windows.h>
#include "game_catalog.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <winrt/Windows.Foundation.h>

namespace fs = std::filesystem;

namespace {
std::wstring wide(const std::string &value) {
    return winrt::to_hstring(value).c_str();
}
} // namespace

std::vector<Game> parseGameCatalog(const nlohmann::json &report, const fs::path &workspace) {
    const auto &entries = report.at("games");
    if (report.at("version") != 1 || !entries.is_array())
        throw LocalizedError("windows.errors.invalid_game_catalog");
    std::vector<Game> result;
    for (const auto &entry : entries) {
        auto layout =
            entry.at("layout").is_null()
                ? fs::path{}
                : workspace / L"profile" / fs::u8path(entry.at("layout").get<std::string>());
        auto sample = entry.at("sample").is_null()
                          ? fs::path{}
                          : workspace / fs::u8path(entry.at("sample").get<std::string>());
        auto initials =
            entry.at("initials").is_null() ? L"RC" : wide(entry.at("initials").get<std::string>());
        const auto &warnings = entry.at("warnings");
        if (!warnings.is_array() ||
            !std::all_of(warnings.begin(), warnings.end(), [](const nlohmann::json &warning) {
                return warning.contains("code") && warning.at("code").is_string() &&
                       warning.contains("path") && warning.at("path").is_string();
            }))
            throw LocalizedError("windows.errors.invalid_game_catalog_warnings");
        result.push_back(
            {wide(entry.at("id").get<std::string>()), wide(entry.at("title").get<std::string>()),
             initials, wide(entry.at("system").get<std::string>()), std::move(layout),
             std::move(sample), warnings, entry.at("missing_files").get<std::vector<std::string>>(),
             entry.at("workshop_ready").get<bool>(),
             entry.at("windows_game_test").get<bool>() && entry.at("live_assets_ready").get<bool>(),
             entry.value("windows_legacy_profile", false)});
    }
    return result;
}

std::vector<Game> readGameCatalog(const fs::path &cli, const fs::path &workspace,
                                  const std::wstring &game,
                                  std::wstring (*quoteArg)(const std::wstring &)) {
    auto cmd = quoteArg(cli.wstring()) + L" --workspace " + quoteArg(workspace.wstring()) +
               L" catalog --json";
    if (!game.empty())
        cmd += L" --game " + quoteArg(game);
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE reader = nullptr, writer = nullptr;
    if (!CreatePipe(&reader, &writer, &security, 0))
        throw LocalizedError("windows.errors.could_not_read_the_cli_output");
    if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(reader);
        CloseHandle(writer);
        throw LocalizedError("windows.errors.could_not_set_up_the_cli_output");
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writer;
    si.hStdError = writer;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    const bool started =
        CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                       workspace.c_str(), &si, &pi) != FALSE;
    CloseHandle(writer);
    if (!started) {
        CloseHandle(reader);
        throw LocalizedError(
            "windows.errors.could_not_start_the_catalog_cli_rebuild_the_native_tools");
    }
    CloseHandle(pi.hThread);
    std::string output;
    char chunk[4096];
    DWORD count = 0;
    while (ReadFile(reader, chunk, sizeof(chunk), &count, nullptr) && count)
        output.append(chunk, count);
    CloseHandle(reader);
    DWORD code = 1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (code != 0) {
        if (output.empty())
            throw LocalizedError("windows.errors.could_not_load_the_game_catalog");
        throw std::runtime_error(output);
    }
    return parseGameCatalog(nlohmann::json::parse(output), workspace);
}

Game refreshSelectedGame(Game &listed, std::vector<Game> current, bool &markerChanged) {
    if (current.size() != 1 || current.front().id != listed.id)
        throw LocalizedError("windows.errors.invalid_selected_game_in_the_catalog");
    markerChanged = listed.warnings.empty() != current.front().warnings.empty();
    listed.warnings = current.front().warnings;
    listed.missingFiles = current.front().missingFiles;
    return std::move(current.front());
}
