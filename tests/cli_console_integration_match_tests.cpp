#include "console_integration_match.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

static void write(const fs::path &path, const std::string &content) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << content;
    if (!out)
        throw std::runtime_error("test fixture write failed");
}

static void game(const fs::path &deployments, const std::string &id) {
    const auto base = deployments / id;
    const auto version = base / "versions/v1";
    const auto split = id.find('-');
    write(version / "launch.json", "{\"game\":\"" + id + "\",\"device\":\"rg-ds\"}");
    write(version / "profile" / id.substr(0, split) / id.substr(split + 1) / "profile.json",
          "{\"id\":\"" + id + "\",\"sha1\":\"a9993e364706816aba3e25717850c26c9cd0d89d\"}");
    fs::create_symlink(version, base / "current");
}

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-integration-match-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto rom = root / "arbitrary.sfc", deployments = root / "installed";
        write(rom, "abc");
        game(deployments, "snes-demo");
        auto found = cli::match_installed_profile(deployments, rom);
        if (!found || found->game != "snes-demo" || found->device != "rg-ds")
            throw std::runtime_error("installed profile was not recognized");
        auto renamed = root / "game.custom";
        write(renamed, "abc");
        if (!cli::match_installed_profile(deployments, renamed))
            throw std::runtime_error("raw ROM was matched by filename instead of content");
        auto unsupported = root / "game.7z";
        write(unsupported, "abc");
        if (cli::match_installed_profile(deployments, unsupported))
            throw std::runtime_error("unsupported archive was accepted as a raw ROM");
        write(rom, "other");
        if (cli::match_installed_profile(deployments, rom))
            throw std::runtime_error("unmatched ROM was accepted");
        write(rom, "abc");
        game(deployments, "snes-duplicate");
        bool rejected = false;
        try {
            cli::match_installed_profile(deployments, rom);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("ambiguous profile was accepted");
        fs::remove_all(root);
        std::cout << "PASS: installed profile matching, unknown ROM and ambiguity\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
