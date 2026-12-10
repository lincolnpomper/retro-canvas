#include "scaffold.hpp"
#include "companion.hpp"
#include "layout.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-cli-scaffold-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root / "profile");
        std::ofstream(root / "profile/index.json")
            << Json{{"version", 1}, {"default", "old/layout.json"}, {"profiles", Json::object()}};
        cli::scaffold(root, "example-game", "gba", "Example Game", "eg");
        Json profile;
        std::ifstream(root / "profile/gba/example-game/profile.json") >> profile;
        if (profile.at("initials") != "EG" || profile.at("design_only") != true ||
            profile.contains("sha1") || profile.contains("interpreter"))
            throw std::runtime_error("invalid generated profile");
        Json index;
        std::ifstream(root / "profile/index.json") >> index;
        if (index.at("profiles").at("gba-example-game") != "gba/example-game/layout.json")
            throw std::runtime_error("index was not updated");
        auto layout = companion::load_layout(root / "profile/gba/example-game/layout.json");
        companion::validate_sample_data(layout, root / "sample-data/gba/gba-example-game.json");
        auto reject = [&](const std::string &game, const std::string &badge) {
            try {
                cli::scaffold(root, game, "gba", "Another Game", badge);
            } catch (const std::exception &) {
                return;
            }
            throw std::runtime_error("scaffold accepted an invalid or conflicting game");
        };
        reject("another", "eG");
        reject("another", "A");
        reject("../escape", "ABC");
        reject("example-game", "XY");
        if (fs::exists(root / "profile/gba/another") || fs::exists(root / "escape"))
            throw std::runtime_error("failed scaffold left game files");
        Json unchanged;
        std::ifstream(root / "profile/index.json") >> unchanged;
        if (unchanged != index)
            throw std::runtime_error("rejected scaffold changed index");
        fs::remove_all(root);
        std::cout << "PASS: CLI scaffold, validation and collision protection\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
