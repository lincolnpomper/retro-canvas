#include "console_check.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-console-check-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto game = root / "profile/gba/demo", shared = root / "profile/shared";
        fs::create_directories(game);
        fs::create_directories(shared);
        std::ofstream(root / "profile/index.json")
            << Json{{"version", 1},
                    {"default", "gba/demo/layout.json"},
                    {"profiles", {{"gba-demo", "gba/demo/layout.json"}}}};
        std::ofstream(game / "layout.json") << "{}";
        std::ofstream(game / "demo.lua") << "-- test";
        std::ofstream(game / "icon.png") << "test";
        std::ofstream(shared / "font.png") << "test";
        std::ofstream(game / "profile.json") << Json{{"id", "gba-demo"},
                                                     {"title", "Demo"},
                                                     {"sha1", std::string(40, 'a')},
                                                     {"interpreter", "demo.lua"}};
        std::ofstream(game / "components.json")
            << Json{{"components", {{"icon", {{"file", "icon.png"}}}}}};
        auto binary = root / "retro-canvas";
        unsigned char header[20] = {0x7f, 'E', 'L', 'F', 2, 1};
        header[18] = 183;
        {
            std::ofstream out(binary, std::ios::binary);
            out.write(reinterpret_cast<char *>(header), 20);
        }
        auto ready = cli::console_check(root, "gba-demo", binary);
        if (ready.at("core") != "mgba" || ready.at("catalog_assets_checked") != true)
            throw std::runtime_error("console check result incorrect");
        bool invalid = false;
        {
            std::ofstream out(binary, std::ios::binary);
            out << "Windows";
        }
        try {
            cli::console_check(root, "gba-demo", binary);
        } catch (const std::exception &) {
            invalid = true;
        }
        if (!invalid)
            throw std::runtime_error("Invalid architecture accepted");
        {
            std::ofstream out(binary, std::ios::binary);
            out.write(reinterpret_cast<char *>(header), 20);
        }
        fs::remove(game / "icon.png");
        invalid = false;
        try {
            cli::console_check(root, "gba-demo", binary);
        } catch (const std::exception &) {
            invalid = true;
        }
        if (!invalid)
            throw std::runtime_error("Missing asset accepted");
        invalid = false;
        try {
            cli::console_check(root, "../escape", binary);
        } catch (const std::exception &) {
            invalid = true;
        }
        if (!invalid)
            throw std::runtime_error("Unsafe game ID accepted");
        fs::remove_all(root);
        std::cout << "PASS: console ELF, game profile and required asset checks\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
