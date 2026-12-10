#include "session_recycle.hpp"
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

static void check(bool value) {
    if (!value)
        throw std::runtime_error("recycle safety check failed");
}

int main() {
    auto root = fs::temp_directory_path() /
                (L"retro-canvas-recycle-test-" + std::to_wstring(GetCurrentProcessId()));
    PROCESS_INFORMATION pi{};
    try {
        fs::create_directories(root);
        auto path = root / L"session-20261130-120000-123456-abcdefgh";
        fs::create_directory(path);
        std::ofstream(path / L"profile-id.txt") << "game\n";
        std::ofstream(path / L"retroarch.pid") << GetCurrentProcessId();
        auto selected = listSavedSessions(root, L"game");
        int moved = 0;
        auto move = [&](const fs::path &) { ++moved; };
        auto stopped = [] { return false; };
        bool rejected = false;
        try {
            recycleSessions(root, L"game", selected, stopped, move);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        check(rejected);
        check(moved == 0);
        wchar_t system[MAX_PATH];
        GetSystemDirectoryW(system, MAX_PATH);
        std::wstring cmd = L"\"" + (fs::path(system) / L"cmd.exe").wstring() + L"\" /c exit 0";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        check(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                             nullptr, nullptr, &si, &pi));
        WaitForSingleObject(pi.hProcess, INFINITE);
        CloseHandle(pi.hThread);
        pi.hThread = nullptr;
        std::ofstream(path / L"retroarch.pid") << pi.dwProcessId;
        selected = listSavedSessions(root, L"game");
        check(selected.size() == 1 && selected[0].activity == SessionActivity::inactive);
        rejected = false;
        try {
            recycleSessions(root, L"game", selected, stopped, [](const fs::path &) {
                throw std::runtime_error("Recycle Bin unavailable");
            });
        } catch (const std::runtime_error &e) {
            rejected = std::string(e.what()).find("0 session(s) moved") != std::string::npos;
        }
        check(rejected && fs::exists(path));
        recycleSessions(root, L"game", selected, stopped, move);
        check(moved == 1);
        rejected = false;
        try {
            recycleSessions(root, L"game", selected, [] { return true; }, move);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        check(rejected);
        check(moved == 1);
        std::ofstream(path / L"profile-id.txt", std::ios::trunc) << "other\n";
        rejected = false;
        try {
            recycleSessions(root, L"game", selected, stopped, move);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        check(rejected);
        check(moved == 1);
        std::ofstream(path / L"profile-id.txt", std::ios::trunc) << "game\n";
        auto oldPath = root / L"old-folder";
        fs::rename(path, oldPath);
        fs::create_directory(path);
        std::ofstream(path / L"profile-id.txt") << "game\n";
        std::ofstream(path / L"retroarch.pid") << pi.dwProcessId;
        rejected = false;
        try {
            recycleSessions(root, L"game", selected, stopped, move);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        check(rejected);
        check(moved == 1);
        auto permanent = root / L"session-20261130-120001-123456-abcdefgh";
        fs::create_directory(permanent);
        std::ofstream(permanent / L"profile-id.txt") << "game\n";
        std::ofstream(permanent / L"retroarch.pid") << pi.dwProcessId;
        std::ofstream(permanent / L"copy.srm") << "test save";
        auto listed = listSavedSessions(root, L"game");
        auto match = std::find_if(listed.begin(), listed.end(),
                                  [&](const auto &item) { return item.path == permanent; });
        check(match != listed.end() && match->activity == SessionActivity::inactive);
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
        try {
            recycleSessions(root, L"game", {*match}, stopped, deleteSessionPermanently, "deleted");
        } catch (...) {
            CoUninitialize();
            throw;
        }
        CoUninitialize();
        check(!fs::exists(permanent));
        CloseHandle(pi.hProcess);
        fs::remove_all(root);
        return 0;
    } catch (const std::exception &e) {
        if (pi.hThread)
            CloseHandle(pi.hThread);
        if (pi.hProcess)
            CloseHandle(pi.hProcess);
        fs::remove_all(root);
        std::cerr << e.what() << '\n';
        return 1;
    }
}
