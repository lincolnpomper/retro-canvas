#include "sessions.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-cli-sessions-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto valid = root / "session-20260101-120000-123456-abcdefgh";
        auto second = root / "session-20260101-120001-123456-abcdefgh";
        auto unrelated = root / "my-files";
        fs::create_directories(valid);
        fs::create_directories(unrelated);
        const auto save = valid / "gba-demo.srm";
        const auto marker = valid / "profile-id.txt";
        std::ofstream(save) << "save";
        std::ofstream(marker, std::ios::binary) << "gba-demo\r\n";
        std::ofstream(unrelated / "original.srm") << "original";
        std::error_code symlink_error;
        fs::create_directory_symlink(unrelated, root / "session-20260101-120002-123456-abcdefgh",
                                     symlink_error);
        auto found = cli::sessions(root);
        if (found.size() != 1 || found[0] != valid)
            throw std::runtime_error("invalid session selection");
        const auto listed = cli::sessions_for_game(root, "gba-demo");
        if (listed.size() != 1 || listed.front().path != valid || !listed.front().has_save ||
            !cli::sessions_for_game(root, "snes-other").empty())
            throw std::runtime_error("game session filtering or save detection failed");
        fs::create_directory(second);
        std::ofstream(second / "profile-id.txt") << "gba-demo\n";
        fs::create_symlink(save, second / "gba-demo.srm", symlink_error);
        const auto with_missing_save = cli::sessions_for_game(root, "gba-demo");
        if (with_missing_save.size() != 2 || with_missing_save.back().path != second ||
            with_missing_save.back().has_save)
            throw std::runtime_error("missing or symlinked save was counted");
        std::ofstream(second / "profile-id.txt") << "gba-demo\nsnes-other\n";
        if (cli::sessions_for_game(root, "gba-demo").size() != 1)
            throw std::runtime_error("multiple game IDs were accepted");
        std::ofstream(second / "profile-id.txt") << "gba-demo" << std::string(4096, ' ');
        if (cli::sessions_for_game(root, "gba-demo").size() != 1)
            throw std::runtime_error("oversized game marker was accepted");
        fs::remove(second / "profile-id.txt");
        fs::create_symlink(marker, second / "profile-id.txt", symlink_error);
        if (cli::sessions_for_game(root, "gba-demo").size() != 1)
            throw std::runtime_error("symlinked game marker was accepted");
        bool rejected = false;
        try {
            cli::clean_sessions(root, found, [] { return true; });
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected || !fs::exists(save))
            throw std::runtime_error("active session was not protected");
        cli::clean_sessions(root, found, [] { return false; });
        if (fs::exists(valid) || !fs::exists(second) || !fs::exists(unrelated / "original.srm"))
            throw std::runtime_error("clean removed unexpected files");
        fs::remove_all(root);
        std::cout << "PASS: session selection, active-game protection and bounded deletion\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
