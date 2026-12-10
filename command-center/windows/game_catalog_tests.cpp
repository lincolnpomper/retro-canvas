#include "game_catalog.hpp"
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using nlohmann::json;

int main() {
    try {
        const auto workspace = fs::current_path();
        auto report = json::parse(R"({
            "version": 1,
            "games": [{
                "id": "gba-example", "title": "Example", "system": "GBA",
                "initials": null, "layout": "gba/example/layout.json",
                "sample": null, "warnings": [], "missing_files": [],
                "workshop_ready": true, "windows_game_test": true, "live_assets_ready": true
            }]
        })");
        auto games = parseGameCatalog(report, workspace);
        if (games.size() != 1 || games[0].id != L"gba-example" || games[0].initials != L"RC" ||
            games[0].layout != workspace / L"profile/gba/example/layout.json" ||
            !games[0].sample.empty() || !games[0].workshopReady || !games[0].gameTesting)
            throw std::runtime_error("Catalog fields were not loaded correctly.");
        report["games"][0]["live_assets_ready"] = false;
        if (parseGameCatalog(report, workspace)[0].gameTesting)
            throw std::runtime_error("Missing live assets did not disable game testing.");
        report["games"][0]["live_assets_ready"] = true;
        report["games"][0]["windows_game_test"] = false;
        if (parseGameCatalog(report, workspace)[0].gameTesting)
            throw std::runtime_error("Windows game-test capability was ignored.");
        report["games"][0]["windows_legacy_profile"] = true;
        if (!parseGameCatalog(report, workspace)[0].legacyProfile)
            throw std::runtime_error("Legacy Windows profile was not loaded.");
        report["games"][0]["warnings"] =
            json::array({{{"code", "missing_file"}, {"path", "profile.json"}}});
        report["games"][0]["missing_files"] = json::array({"profile.json"});
        auto listed = games[0];
        bool changed = false;
        auto refreshed = refreshSelectedGame(listed, parseGameCatalog(report, workspace), changed);
        if (!changed || listed.warnings.size() != 1 || listed.missingFiles.size() != 1 ||
            refreshed.gameTesting)
            throw std::runtime_error("Selected game warnings were not refreshed.");
        report["games"][0]["warnings"] = json::array();
        report["games"][0]["missing_files"] = json::array();
        refreshSelectedGame(listed, parseGameCatalog(report, workspace), changed);
        if (!changed || !listed.warnings.empty() || !listed.missingFiles.empty())
            throw std::runtime_error("Resolved warnings were not cleared.");
        report["games"][0]["warnings"] = json::array({{{"code", 7}, {"path", "profile.json"}}});
        bool rejected = false;
        try {
            parseGameCatalog(report, workspace);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("Invalid warnings were accepted.");
        rejected = false;
        try {
            refreshSelectedGame(listed, {}, changed);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected || !listed.warnings.empty())
            throw std::runtime_error("Invalid selected game was accepted.");
        std::cout << "PASS: catalog parsing and selected game refresh\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
