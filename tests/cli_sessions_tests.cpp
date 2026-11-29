#include "sessions.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
int main() {
    auto root = fs::temp_directory_path() / ("retro-cli-sessions-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto valid = root / "session-20260101-120000-123456-abcdefgh";
        auto second = root / "session-20260101-120001-123456-abcdefgh";
        auto unrelated = root / "my-files";
        fs::create_directories(valid); fs::create_directories(unrelated);
        std::ofstream(valid / "copy.srm") << "save";
        std::ofstream(valid / "profile-id.txt") << "gba-demo\n";
        std::ofstream(unrelated / "original.srm") << "original";
        std::error_code symlink_error;
        fs::create_directory_symlink(unrelated, root / "session-20260101-120002-123456-abcdefgh", symlink_error);
        auto found = cli::sessions(root);
        if (found.size() != 1 || found[0] != valid) throw std::runtime_error("invalid session selection");
        if (cli::sessions_for_game(root,"gba-demo") != found || !cli::sessions_for_game(root,"snes-other").empty()) throw std::runtime_error("game session filtering failed");
        bool rejected = false;
        try { cli::clean_sessions(root, found, [] { return true; }); } catch (const std::exception &) { rejected = true; }
        if (!rejected || !fs::exists(valid / "copy.srm")) throw std::runtime_error("active session was not protected");
        fs::create_directories(second);
        cli::clean_sessions(root, found, [] { return false; });
        if (fs::exists(valid) || !fs::exists(second) || !fs::exists(unrelated / "original.srm")) throw std::runtime_error("clean removed unexpected files");
        fs::remove_all(root); std::cout << "PASS: session selection, active-game protection and bounded deletion\n"; return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n'; fs::remove_all(root); return 1;
    }
}
