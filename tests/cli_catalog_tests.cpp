#include "catalog.hpp"
#include <chrono>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using companion::Json;

int main() {
    const auto root = fs::temp_directory_path() /
                      ("retro-catalog-" +
                       std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto workspace = root / "workspace";
    auto write = [&](const fs::path &path, const std::string &data) {
        fs::create_directories((workspace / path).parent_path());
        std::ofstream file(workspace / path);
        file << data;
        if (!file)
            throw std::runtime_error("Cannot write fixture.");
    };
    auto require = [](bool condition, const char *message) {
        if (!condition)
            throw std::runtime_error(message);
    };
    try {
        write("profile/index.json", Json{{"version", 1},
                                         {"profiles",
                                          {{"gba-escape", "../outside.json"},
                                           {"gba-first", "gba/first/custom.json"},
                                           {"snes-missing", "snes/missing/layout.json"}}}}
                                        .dump());
        write("profile/gba/unregistered/profile.json", R"({"id":"gba-unregistered"})");
        write("profile/gba/first/profile.json",
              R"({"id":"gba-first","title":"The First Game","initials":"FG"})");
        // The catalog must not parse layout, component, font or sample contents.
        write("profile/gba/first/custom.json", "{");
        write("profile/gba/first/components.json", "{");
        write("profile/shared/font.png", "");
        write("workshop/sample-data/gba/gba-first.json", "{");
        const auto entries = cli::game_catalog(workspace).at("games");
        require(entries.size() == 3, "The index must determine catalog membership.");
        require(entries[0].at("layout").is_null() &&
                    entries[0].at("warnings")[0].at("code") == "invalid_entry",
                "An escaping path must remain visible as an unusable entry.");
        const auto &game = entries[1];
        require(game.at("title") == "The First Game" && game.at("initials") == "FG" &&
                    game.at("system") == "GBA",
                "Incorrect display metadata.");
        require(game.at("layout") == "gba/first/custom.json" &&
                    game.at("sample") == "workshop/sample-data/gba/gba-first.json",
                "Incorrect asset paths.");
        require(game.at("warnings").empty() && game.at("workshop_ready") == true &&
                    game.at("windows_game_test") == false && game.at("macos_game_test") == false,
                "A Workshop-only game must remain usable without live support.");
        require(game.at("windows_legacy_profile") == false,
                "A profile must not require Windows session metadata.");
        require(entries[2].at("id") == "snes-missing" &&
                    entries[2].at("layout") == "snes/missing/layout.json" &&
                    entries[2].at("warnings").size() == 4 &&
                    entries[2].at("workshop_ready") == false,
                "Missing assets must not drop a game.");
        require(entries[2].at("missing_files") ==
                    Json::array({"profile/snes/missing/layout.json",
                                 "profile/snes/missing/components.json",
                                 "profile/snes/missing/profile.json"}),
                "Missing files must be grouped without including other warnings.");

        write("profile/gba/first/profile.json",
              R"({"id":"gba-first","sha1":"abc","interpreter":"interpreter.lua"})");
        write("profile/gba/first/interpreter.lua", "return {}");
        auto selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("windows_game_test") == true &&
                    selected[0].at("windows_legacy_profile") == false,
                "A supported game with an interpreter must not need Windows session metadata.");
        write("profile/gba/first/profile.json",
              R"({"id":"gba-first","capabilities":{"macos":{"game_test":false}}})");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("windows_game_test") == false &&
                    selected[0].at("windows_legacy_profile") == false,
                "An explicitly described design-only profile must not be marked legacy.");
        fs::remove(workspace / "workshop/sample-data/gba/gba-first.json");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected.size() == 1 && selected[0].at("workshop_ready") == false &&
                    selected[0].at("live_assets_ready") == true,
                "A missing sample must affect only Workshop.");
        write("workshop/sample-data/gba-first.json", "{}");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("warnings").empty() && selected[0].at("workshop_ready") == true,
                "Restoring the sample must clear the warning.");
        write("sample-data/gba/gba-first.json", "{}");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("sample") == "sample-data/gba/gba-first.json" &&
                    selected[0].at("workshop_ready") == true,
                "The new sample directory must take precedence over a legacy directory.");
        fs::remove(workspace / "profile/gba/first/profile.json");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("warnings").size() == 1 && selected[0].at("workshop_ready") == true,
                "Missing metadata must not block Workshop.");
        write("profile/gba/first/profile.json", "{");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("warnings")[0].at("code") == "invalid_profile" &&
                    selected[0].at("windows_legacy_profile") == false,
                "Malformed metadata must be reported without marking the profile legacy.");
#ifndef _WIN32
        std::ofstream(root / "outside.json") << "{}";
        fs::remove(workspace / "profile/gba/first/custom.json");
        fs::create_symlink(root / "outside.json", workspace / "profile/gba/first/custom.json");
        selected = cli::game_catalog(workspace, "gba-first").at("games");
        require(selected[0].at("layout").is_null(),
                "A symlink outside the workspace must not be used.");
#endif
    } catch (const std::exception &e) {
        fs::remove_all(root);
        std::cerr << e.what() << '\n';
        return 1;
    }
    fs::remove_all(root);
}
