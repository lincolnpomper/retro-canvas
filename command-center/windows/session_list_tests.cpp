#include "session_list.hpp"
#include "localized_error.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

static void check(bool value) {
    if (!value)
        throw std::runtime_error("session list check failed");
}

int main() {
    auto root = fs::temp_directory_path() /
                (L"retro-canvas-session-test-" + std::to_wstring(GetCurrentProcessId()));
    try {
        fs::create_directories(root);
        auto a = root / L"session-20261130-120000-123456-abcdefgh";
        auto b = root / L"session-20261130-120001-123456-abcdefgh";
        auto wrong = root / L"session-20261130-120002-123456-abcdefgh";
        fs::create_directory(a);
        fs::create_directory(b);
        fs::create_directory(wrong);
        std::ofstream(a / L"profile-id.txt") << "game\n";
        std::ofstream(a / L"game.srm") << "save";
        std::ofstream(a / L"retroarch.pid") << GetCurrentProcessId();
        std::ofstream(b / L"profile-id.txt") << "game\n";
        std::ofstream(wrong / L"profile-id.txt") << "other\n";
        auto list = listSavedSessions(root, L"game");
        check(list.size() == 2 && list[0].path == b && list[1].path == a);
        check(!list[0].hasSave && list[0].activity == SessionActivity::unknown);
        check(list[1].hasSave && list[1].activity == SessionActivity::active);
        std::ofstream(a / L"retroarch.pid") << "invalid";
        check(listSavedSessions(root, L"game")[1].activity == SessionActivity::unknown);
        check(listSavedSessions(root / L"missing", L"game").empty());
        bool invalidIdRejected = false;
        try {
            (void)listSavedSessions(root, L"gam\u00e9");
        } catch (const LocalizedError &e) {
            invalidIdRejected = e.key() == "windows.errors.invalid_game_id";
        }
        check(invalidIdRejected);
        fs::remove_all(root);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
