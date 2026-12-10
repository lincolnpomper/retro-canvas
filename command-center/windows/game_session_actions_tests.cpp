#define NOMINMAX
#include "game_session_actions.hpp"
#include <nlohmann/json.hpp>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

static void check(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}

static std::wstring quoteArg(const std::wstring &value) {
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (auto ch : value) {
        if (ch == L'\\') {
            ++slashes;
            continue;
        }
        if (ch == L'\"') {
            result.append(slashes * 2 + 1, L'\\');
            result += ch;
        } else {
            result.append(slashes, L'\\');
            result += ch;
        }
        slashes = 0;
    }
    result.append(slashes * 2, L'\\');
    return result + L'\"';
}

static int fakeSession(int argc, wchar_t **argv) {
    if (argc != 18 && argc != 20)
        return 13;
    const fs::path workspace = argv[2];
    if (!fs::equivalent(fs::current_path(), workspace) || std::wstring(argv[1]) != L"--workspace" ||
        std::wstring(argv[3]) != L"game" || std::wstring(argv[4]) != L"windows" ||
        fs::path(argv[5]) != workspace / L"ROM file.gba" ||
        std::wstring(argv[6]) != L"--expected" || std::wstring(argv[7]) != L"gba-demo" ||
        std::wstring(argv[8]) != L"--retroarch" ||
        fs::path(argv[9]) != workspace / L"RetroArch.exe" || std::wstring(argv[10]) != L"--cores" ||
        fs::path(argv[11]) != workspace / L"cores" || std::wstring(argv[12]) != L"--sessions" ||
        fs::path(argv[13]) != workspace / L"test sessions" ||
        std::wstring(argv[14]) != L"--game-scale" || std::wstring(argv[16]) != L"--experimental" ||
        std::wstring(argv[17]) != L"--events-json")
        return 13;
    const bool fail = std::wstring(argv[15]) == L"3";
    const bool noStart = std::wstring(argv[15]) == L"4";
    if ((!fail && !noStart && std::wstring(argv[15]) != L"2") ||
        (fail && (argc != 20 || std::wstring(argv[18]) != L"--save" ||
                  fs::path(argv[19]) != workspace / L"save file.srm")) ||
        (!fail && argc != 18))
        return 13;
    const auto output = GetStdHandle(STD_OUTPUT_HANDLE);
    auto write = [&](const std::string &value) {
        DWORD written = 0;
        return WriteFile(output, value.data(), static_cast<DWORD>(value.size()), &written,
                         nullptr) &&
               written == value.size();
    };
    if (!write("not-json\n{\"version\":2,\"event\":\"session_started\"}\n"))
        return 14;
    const auto session = (workspace / L"test sessions" / L"session-\u00e9").u8string();
    const std::string sessionUtf8(session.begin(), session.end());
    if (!noStart && (!write("{\"version\":1,\"event\":\"session_") ||
                     !write("started\",\"path\":" + nlohmann::json(sessionUtf8).dump() + "}\n")))
        return 14;
    if (fail && !write("{\"version\":1,\"event\":\"error\",\"detail\":\"fixture failure\"}"))
        return 14;
    return fail ? 7 : 0;
}

int wmain(int argc, wchar_t **argv) {
    if (argc > 1)
        return fakeSession(argc, argv);
    const auto workspace =
        fs::temp_directory_path() /
        (L"retro game session \u00e9 " +
         std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(workspace);
        wchar_t executable[32768]{};
        const auto length =
            GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
        check(length > 0 && length < std::size(executable), "Cannot find test executable");
        GameSessionOptions options{workspace,
                                   executable,
                                   workspace / L"ROM file.gba",
                                   workspace / L"RetroArch.exe",
                                   workspace / L"cores",
                                   workspace / L"test sessions",
                                   L"gba-demo",
                                   2,
                                   std::nullopt};
        for (int attempt = 0; attempt < 3; ++attempt) {
            options.scale = 2 + attempt;
            options.save =
                attempt == 1 ? std::optional<fs::path>(workspace / L"save file.srm") : std::nullopt;
            auto process = startGameSession(options, quoteArg);
            check(process.process && process.reader && process.monitor,
                  "Cannot monitor fixture process");
            int started = 0;
            DWORD code = 99;
            bool sawStart = false;
            std::string detail;
            fs::path session;
            monitorGameSession(
                process.reader, process.monitor,
                [&](const fs::path &path) {
                    ++started;
                    session = path;
                },
                [&](DWORD result, bool seen, const std::string &error) {
                    code = result;
                    sawStart = seen;
                    detail = error;
                });
            CloseHandle(process.process);
            check(started == (attempt == 2 ? 0 : 1) && sawStart == (attempt != 2),
                  "Invalid or missing start event");
            if (attempt != 2)
                check(session == workspace / L"test sessions" / L"session-\u00e9",
                      "Incorrect Unicode session path");
            check(code == (attempt == 1 ? 7u : 0u), "Unexpected fixture exit code or arguments");
            check(detail == (attempt == 1 ? "fixture failure" : ""),
                  "Incorrect session error detail");
        }
        options.cli = workspace / L"missing.exe";
        bool rejected = false;
        try {
            auto process = startGameSession(options, quoteArg);
            CloseHandle(process.reader);
            CloseHandle(process.monitor);
            CloseHandle(process.process);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        check(rejected, "Missing CLI was accepted");
        fs::remove_all(workspace);
        std::cout << "PASS: game session arguments, process events, errors and exit status\n";
        return 0;
    } catch (const std::exception &e) {
        std::error_code ignored;
        fs::remove_all(workspace, ignored);
        std::cerr << e.what() << '\n';
        return 1;
    }
}
