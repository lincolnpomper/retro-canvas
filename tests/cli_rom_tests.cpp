#include "rom.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-rom-tests-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto assets = root / "profile";
        fs::create_directories(assets / "gba/first");
        fs::create_directories(assets / "snes/second");
        std::ofstream(assets / "gba/first/layout.json") << "{}";
        std::ofstream(assets / "snes/second/layout.json") << "{}";
        std::ofstream(assets / "gba/first/profile.json")
            << Json{{"id", "gba-first"},
                    {"title", "First"},
                    {"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"}};
        std::ofstream(assets / "snes/second/profile.json")
            << Json{{"id", "snes-second"},
                    {"title", "Second"},
                    {"sha1", "da39a3ee5e6b4b0d3255bfef95601890afd80709"}};
        std::ofstream(assets / "index.json") << Json{
            {"version", 1},
            {"default", "gba/first/layout.json"},
            {"profiles",
             {{"gba-first", "gba/first/layout.json"}, {"snes-second", "snes/second/layout.json"}}}};
        auto rom = root / "wrong filename.sfc";
        std::ofstream(rom) << "abc";
        auto correct = cli::identify_rom(root, rom, "gba-first");
        if (!correct.at("matched").get<bool>() || correct.at("game").at("id") != "gba-first")
            throw std::runtime_error("valid SHA-1 was not recognized");
        auto wrong = cli::identify_rom(root, rom, "snes-second");
        if (wrong.at("matched").get<bool>() || wrong.contains("game") ||
            wrong.at("expected") != "snes-second")
            throw std::runtime_error("verification looked beyond the selected game");
        auto discovered = cli::identify_rom(root, rom, "");
        if (!discovered.at("matched").get<bool>() || discovered.at("game").at("id") != "gba-first")
            throw std::runtime_error("catalog search did not identify the ROM");
        std::ofstream(assets / "snes/second/profile.json")
            << Json{{"id", "snes-second"}, {"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"}};
        if (!cli::identify_rom(root, rom, "gba-first").at("matched").get<bool>())
            throw std::runtime_error("another profile's matching hash blocked verification");
        bool ambiguous = false;
        try {
            cli::identify_rom(root, rom, "");
        } catch (const std::exception &) {
            ambiguous = true;
        }
        if (!ambiguous)
            throw std::runtime_error("ambiguous catalog match was accepted");
        std::ofstream(assets / "snes/second/profile.json") << "{";
        if (!cli::identify_rom(root, rom, "gba-first").at("matched").get<bool>())
            throw std::runtime_error("unrelated broken profile blocked verification");
        bool invalid = false;
        try {
            cli::identify_rom(root, rom, "snes-second");
        } catch (const std::exception &) {
            invalid = true;
        }
        if (!invalid)
            throw std::runtime_error("broken selected profile was accepted");
        {
            std::ofstream file(rom);
            file << "modified";
        }
        auto unknown = cli::identify_rom(root, rom, "gba-first");
        if (unknown.at("matched").get<bool>() || unknown.contains("game"))
            throw std::runtime_error("unknown ROM was accepted");
        bool missing = false;
        try {
            cli::identify_rom(root, rom, "unregistered");
        } catch (const std::exception &) {
            missing = true;
        }
        if (!missing)
            throw std::runtime_error("unknown game was accepted");
        fs::remove_all(root);
        std::cout << "PASS: ROM identity by SHA-1, wrong-game and unknown ROM checks\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
