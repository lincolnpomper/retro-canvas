#include "Catalog/game_attention.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

static void check(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}

int main() {
    try {
        const std::map<std::string, std::wstring> strings{
            {"catalog.missing_files", L"Missing"},
            {"catalog.known", L"Known: {path}"},
            {"windows.catalog.check_path", L"Check: {path}"},
            {"workspace.profile_incompatible", L"Old profile"},
            {"requirements.live_testing_is_not_available_for_this_game_yet", L"Unavailable"},
            {"errors.read_settings", L"Settings: {error}"}};
        const LocalizedText text = [&](const char *key) { return strings.at(key); };
        const auto hasText = [&](const std::string &key) { return strings.contains(key); };
        const auto wide = [](const std::string &value) {
            return std::wstring(value.begin(), value.end());
        };
        const auto runtimeMessage = [&](const RuntimeIssue &issue) {
            return wide(issue.messageKey);
        };
        const auto displayError = [&](const std::exception &e) { return wide(e.what()); };
        int checks = 0;
        std::vector<RuntimeIssue> issues;
        const auto checkRuntime = [&] {
            ++checks;
            return issues;
        };
        Game game{};
        game.layout = "layout.json";
        game.warnings = nlohmann::json::array();
        auto result = buildGameAttention(game, true, L"", text, hasText, wide, checkRuntime,
                                         runtimeMessage, displayError);
        check(result.ready && result.message.empty() && !result.showSettings && checks == 1,
              "Ready game differs");
        game.missingFiles = {"first", "second"};
        game.warnings = {{{"code", "missing_file"}, {"path", "first"}},
                         {{"code", "known"}, {"path", "one"}},
                         {{"code", "unknown"}, {"path", "two"}}};
        result = buildGameAttention(game, false, L"", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(!result.ready && !result.showSettings && checks == 2 &&
                  result.message == L"Missing\nfirst\nsecond\nUnavailable\nKnown: one\nCheck: two",
              "Catalog warnings differ");
        game.legacyProfile = true;
        result = buildGameAttention(game, false, L"", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(result.showWorkspaceUpdate &&
                  result.message.find(L"Old profile") != std::wstring::npos,
              "Old profile did not offer workspace update.");
        result = buildGameAttention(game, false, L"Catalog error", text, hasText, wide,
                                    checkRuntime, runtimeMessage, displayError);
        check(!result.showWorkspaceUpdate, "Catalog failure offered a workspace update.");
        game.legacyProfile = false;
        result = buildGameAttention(game, true, L"Catalog error", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(!result.ready && checks == 3 &&
                  result.message ==
                      L"Catalog error\nMissing\nfirst\nsecond\nKnown: one\nCheck: two",
              "Catalog error differs");
        game.missingFiles.clear();
        game.warnings = nlohmann::json::array();
        issues = {{"panel missing", false}};
        result = buildGameAttention(game, true, L"", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(!result.ready && !result.showSettings && result.message == L"panel missing" &&
                  checks == 4,
              "Non-settings runtime issue differs");
        issues = {{"panel missing", false}, {"core missing", true}};
        result = buildGameAttention(game, true, L"", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(!result.ready && result.showSettings &&
                  result.message == L"panel missing\ncore missing" && checks == 5,
              "Runtime issues differ");
        result = buildGameAttention(game, false, L"", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(!result.ready && result.showSettings &&
                  result.message.find(L"core missing") != std::wstring::npos && checks == 6,
              "Missing core was hidden for an unavailable game");
        const auto failingCheck = []() -> std::vector<RuntimeIssue> {
            throw std::runtime_error("unreadable");
        };
        result = buildGameAttention(game, true, L"", text, hasText, wide, failingCheck,
                                    runtimeMessage, displayError);
        check(!result.ready && result.showSettings && result.message == L"Settings: unreadable",
              "Settings failure differs");
        game.layout.clear();
        result = buildGameAttention(game, false, L"", text, hasText, wide, checkRuntime,
                                    runtimeMessage, displayError);
        check(!result.ready && result.message.empty() && checks == 6, "Missing layout differs");
        std::cout << "PASS: game attention and requirements\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
