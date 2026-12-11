#include "game_attention.hpp"

GameAttention
buildGameAttention(const Game &game, bool canTest, const std::wstring &catalogIssue,
                   const LocalizedText &text,
                   const std::function<bool(const std::string &)> &hasText,
                   const std::function<std::wstring(const std::string &)> &wide,
                   const std::function<std::vector<RuntimeIssue>()> &checkRuntime,
                   const std::function<std::wstring(const RuntimeIssue &)> &runtimeMessage,
                   const std::function<std::wstring(const std::exception &)> &displayError) {
    GameAttention result;
    auto append = [&](const std::wstring &line) {
        if (!result.message.empty())
            result.message += L"\n";
        result.message += line;
    };
    if (!catalogIssue.empty())
        append(catalogIssue);
    if (!game.missingFiles.empty()) {
        auto missing = text("catalog.missing_files");
        for (const auto &path : game.missingFiles)
            missing += L"\n" + wide(path);
        append(missing);
    }
    if (catalogIssue.empty() && !game.layout.empty() && !canTest)
        append(text("requirements.live_testing_is_not_available_for_this_game_yet"));
    if (catalogIssue.empty() && !game.layout.empty() && game.legacyProfile) {
        append(text("workspace.profile_incompatible"));
        result.showWorkspaceUpdate = true;
    }
    for (const auto &warning : game.warnings) {
        if (warning.at("code") == "missing_file")
            continue;
        const auto key = "catalog." + warning.at("code").get<std::string>();
        auto line = hasText(key) ? text(key.c_str()) : text("windows.catalog.check_path");
        const auto pos = line.find(L"{path}");
        if (pos != std::wstring::npos)
            line.replace(pos, 6, wide(warning.at("path").get<std::string>()));
        append(line);
    }
    result.ready = catalogIssue.empty() && canTest;
    if (catalogIssue.empty() && !game.layout.empty()) {
        try {
            const auto issues = checkRuntime();
            for (const auto &issue : issues) {
                append(runtimeMessage(issue));
                result.showSettings |= issue.settingsAction;
            }
            result.ready = result.ready && issues.empty();
        } catch (const std::exception &e) {
            auto line = text("errors.read_settings");
            const auto pos = line.find(L"{error}");
            if (pos != std::wstring::npos)
                line.replace(pos, 7, displayError(e));
            append(line);
            result.showSettings = true;
            result.ready = false;
        }
    }
    return result;
}
