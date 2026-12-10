#include "memory_import.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

namespace {
void write(const fs::path &p, const Json &value) {
    std::ofstream out(p);
    out << value.dump(2);
    if (!out)
        throw std::runtime_error("Cannot write fixture");
}

void source_fixture(const fs::path &root, const std::string &game) {
    auto dir = root / "json" / game;
    fs::create_directories(dir);
    Json ram = Json::array();
    for (const auto *symbol : {"gMainGameMode", "gSubGameMode1", "gCurrentArea", "gCurrentRoom",
                               "gDifficulty", "gEventCounter"})
        ram.push_back({{"name", symbol}, {"addr", 0x03000010}, {"type", "u8"}});
    ram.push_back(
        {{"name", "gEquipment"}, {"addr", {{"U", 0x03001000}}}, {"type", "struct Equipment"}});
    ram.push_back({{"name", "gSamusData"}, {"addr", 0x03002000}, {"type", "struct Samus"}});
    ram.push_back({{"name", "gInGameTimer"}, {"addr", 0x03003000}, {"type", "struct Timer"}});
    Json equipment = Json::array();
    int offset = 0;
    for (const auto *member :
         {"currentEnergy", "maxEnergy", "currentMissiles", "maxMissiles", "currentPowerBombs",
          "maxPowerBombs", "beamStatus", "weaponsStatus", "suitMiscStatus", "securityHatchLevel",
          "downloadedMaps", "currentSuperMissiles", "maxSuperMissiles", "beamBombs",
          "beamBombsActivation", "suitMisc", "suitMiscActivation", "downloadedMapStatus"}) {
        equipment.push_back({{"name", member}, {"offset", offset}, {"type", "u16"}});
        offset += 2;
    }
    Json samus = Json::array({{{"name", "xPosition"}, {"offset", 4}, {"type", "u16"}},
                              {{"name", "yPosition"}, {"offset", 6}, {"type", "u16"}}});
    Json timer = Json::array({{{"name", "hours"}, {"offset", 0}, {"type", "u8"}},
                              {{"name", "minutes"}, {"offset", 1}, {"type", "u8"}},
                              {{"name", "seconds"}, {"offset", 2}, {"type", "u8"}}});
    Json structs =
        Json::array({{{"name", "Equipment"}, {"vars", equipment}, {"loc", "equipment.h"}},
                     {{"name", "Samus"}, {"vars", samus}},
                     {{"name", "Timer"}, {"vars", timer}}});
    write(dir / "ram.json", ram);
    write(dir / "structs.json", structs);
    write(dir / "typedefs.json", Json::array());
    write(dir / "enums.json", Json::array({{{"name", "GameMode"}}, {{"name", "UnusedEnum"}}}));
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-import-test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto workspace = root / "workspace", source = root / "reference",
             git = source / ".git/refs/heads";
        fs::create_directories(git);
        {
            std::ofstream(source / ".git/HEAD") << "ref: refs/heads/main\n";
            std::ofstream(git / "main") << std::string(40, 'a') << '\n';
        }
        source_fixture(source, "mf");
        source_fixture(source, "zm");
        for (const auto &entry : std::vector<std::pair<std::string, std::string>>{
                 {"metroid-fusion", "gba-metroid-fusion"},
                 {"metroid-zero-mission", "gba-metroid-zero-mission"}}) {
            auto dir = workspace / "profile/gba" / entry.first;
            fs::create_directories(dir);
            write(dir / "profile.json", {{"id", entry.second},
                                         {"initials", "MF"},
                                         {"sha1", std::string(40, 'b')},
                                         {"interpreter", "game.lua"},
                                         {"fields", Json::object()}});
        }
        auto profiles = cli::import_memory_maps(workspace, source);
        auto fusion = profiles.at("metroid-fusion"), zero = profiles.at("metroid-zero-mission");
        if (fusion.at("fields").at("energy").at("address") != "0x03001000" ||
            fusion.at("fields").at("x").at("address") != "0x03002004" ||
            zero.at("gameplay_mode") != 4)
            throw std::runtime_error("memory field conversion failed");
        if (fusion.at("sha1") != std::string(40, 'b') || fusion.at("interpreter") != "game.lua" ||
            fusion.at("initials") != "MF")
            throw std::runtime_error("profile identity or interpreter was lost");
        if (fusion.at("source").at("revision") != std::string(40, 'a') ||
            fusion.at("enums").size() != 1)
            throw std::runtime_error("provenance or enum filtering failed");
        auto output = root / "generated";
        cli::write_memory_maps(profiles, output);
        if (!fs::is_regular_file(output / "metroid-fusion.json") ||
            !fs::is_regular_file(output / "metroid-zero-mission.json"))
            throw std::runtime_error("generated files missing");
        bool rejected = false;
        try {
            cli::write_memory_maps(profiles, output);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("existing output directory was overwritten");
        Json original;
        std::ifstream(workspace / "profile/gba/metroid-fusion/profile.json") >> original;
        if (original.at("fields").size() != 0)
            throw std::runtime_error("workspace profile was modified");
        fs::remove_all(root);
        std::cout << "PASS: memory import, provenance and non-destructive output\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
