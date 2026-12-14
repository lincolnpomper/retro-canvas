#include "console_prepare.hpp"
#include "sha256.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

namespace {
void write(const fs::path &path, const std::string &value) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << value;
    if (!out)
        throw std::runtime_error("fixture write failed");
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-console-prepare-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto workspace = root / "workspace", package = workspace / "profile/gba/demo",
             binary = root / "renderer", launcher = root / "launcher", output = root / "prepared";
        std::string elf(20, '\0');
        elf[0] = 0x7f;
        elf[1] = 'E';
        elf[2] = 'L';
        elf[3] = 'F';
        elf[4] = 2;
        elf[5] = 1;
        elf[18] = static_cast<char>(183);
        write(binary, elf);
        write(launcher, elf);
        write(workspace / "profile/index.json",
              Json{{"version", 1},
                   {"default", "gba/demo/layout.json"},
                   {"profiles", {{"gba-demo", "gba/demo/layout.json"}}}}
                  .dump());
        write(package / "layout.json", "{}");
        write(package / "demo.lua", "-- test");
        write(package / "images/icon.png", "png");
        write(package / "notes.md", "not deployed");
        write(package / "private.srm", "save");
        write(package / "profile.json", Json{{"id", "gba-demo"},
                                             {"title", "Demo"},
                                             {"sha1", std::string(40, 'a')},
                                             {"interpreter", "demo.lua"}}
                                            .dump());
        write(package / "components.json",
              Json{{"components", {{"icon", {{"file", "images/icon.png"}}}}}}.dump());
        write(workspace / "profile/shared/font.png", "font");
        auto request = cli::prepare_console(
            workspace, "gba-demo", binary, launcher, output, std::string(32, 'a'), "/roms/demo.gba",
            "/usr/lib/libretro/mgba_libretro.so", "/saves/demo.srm");
        if (!fs::is_regular_file(output / "request.json") ||
            !fs::is_regular_file(output / "payload/profile/gba/demo/images/icon.png"))
            throw std::runtime_error("Payload files missing");
        if (request.at("device") != "rg-ds-plus")
            throw std::runtime_error("Legacy deployment does not default to RG DS Plus");
        auto original = cli::prepare_console(
            workspace, "gba-demo", binary, launcher, root / "original", std::string(32, 'b'),
            "/roms/demo.gba", "/usr/lib/libretro/mgba_libretro.so", "", "rg-ds");
        if (original.at("device") != "rg-ds")
            throw std::runtime_error("RG DS model missing from deployment request");
        auto profile =
            cli::prepare_console(workspace, "gba-demo", binary, {}, root / "profile-only",
                                 std::string(32, 'c'), "", "", "", "rg-ds", true);
        if (profile.at("mode") != "profile" || profile.at("rom") != "")
            throw std::runtime_error("profile deployment incorrectly requires a ROM");
        if (fs::exists(root / "profile-only/payload/bin/retro-canvas-console-launcher"))
            throw std::runtime_error("profile deployment unexpectedly includes the Port launcher");
        if (fs::exists(output / "payload/profile/gba/demo/private.srm") ||
            fs::exists(output / "payload/profile/gba/demo/notes.md"))
            throw std::runtime_error("Private or unnecessary files were included");
        for (auto it = request.at("files").begin(); it != request.at("files").end(); ++it)
            if (cli::sha256_file(output / "payload" / it.key()) != it.value())
                throw std::runtime_error("Payload checksum mismatch");
        bool rejected = false;
        try {
            cli::prepare_console(workspace, "gba-demo", binary, launcher, output,
                                 std::string(32, 'a'), "/roms/demo.gba",
                                 "/usr/lib/libretro/mgba_libretro.so");
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected || !fs::exists(output / "request.json"))
            throw std::runtime_error("Existing output was overwritten");
        rejected = false;
        try {
            cli::prepare_console(workspace, "gba-demo", binary, launcher,
                                 workspace / "profile/gba/demo/new-output", std::string(32, 'a'),
                                 "/roms/demo.gba", "/usr/lib/libretro/mgba_libretro.so");
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected || fs::exists(workspace / "profile/gba/demo/new-output"))
            throw std::runtime_error("Output inside source package was accepted");
        rejected = false;
        try {
            cli::prepare_console(workspace, "gba-demo", binary, launcher, root / "invalid",
                                 std::string(32, 'a'), "/roms/demo.gba",
                                 "/usr/lib/libretro/snes9x_libretro.so");
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected || fs::exists(root / "invalid"))
            throw std::runtime_error("Wrong console core was accepted");
        fs::remove_all(root);
        std::cout << "PASS: console payload preparation, checksums and private file exclusion\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
