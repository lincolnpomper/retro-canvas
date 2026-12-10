#include "session_mac.hpp"
#include "sessions.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
namespace fs = std::filesystem;
using companion::Json;

namespace {
void write(const fs::path &path, const std::string &data) {
    std::ofstream out(path, std::ios::binary);
    out << data;
    if (!out)
        throw std::runtime_error("write failed");
}

std::string read(const fs::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("read failed");
    return std::string(std::istreambuf_iterator<char>(in), {});
}

std::string quote(const fs::path &path) {
    std::string s = "'";
    for (auto c : path.string())
        s += c == '\'' ? "'\\''" : std::string(1, c);
    return s + "'";
}

void executable(const fs::path &path, const std::string &script) {
    write(path, "#!/bin/sh\n" + script);
    fs::permissions(path, fs::perms::owner_all);
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro session test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto workspace = root / "workspace", package = workspace / "profile/gba/first",
             tools = root / "resources/bin", cores = root / "cores", sessions = root / "sessions";
        fs::create_directories(package);
        fs::create_directories(tools);
        fs::create_directories(cores);
        write(package / "layout.json", Json{{"profile", "gba-first"}}.dump());
        write(package / "first.lua", "-- test");
        write(package / "profile.json", Json{{"id", "gba-first"},
                                             {"title", "First"},
                                             {"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"},
                                             {"interpreter", "first.lua"},
                                             {"capabilities", {{"macos", {{"game_test", true}}}}}}
                                            .dump());
        write(workspace / "profile/index.json",
              Json{{"version", 1},
                   {"default", "gba/first/layout.json"},
                   {"profiles", {{"gba-first", "gba/first/layout.json"}}}}
                  .dump());
        auto rom = root / "rom file.gba", save = root / "original save.srm",
             retroarch = root / "RetroArchFake";
        write(rom, "abc");
        write(save, "original");
        write(cores / "mgba_libretro.dylib", "");
        executable(retroarch, "exec sleep 30\n");
        executable(tools / "retro-canvas",
                   "printf '%s\\n' \"$@\" > " + quote(root / "panel-args") + "\nexit 0\n");
        Json config = {{"retroarch", retroarch.string()},
                       {"retroarch_cores", cores.string()},
                       {"test_sessions", sessions.string()}};
        cli::MacSessionOptions options;
        options.rom = rom;
        options.save = save;
        options.expected_profile = "gba-first";
        options.game_scale = 2;
        auto idle = [] { return false; };
        options.json_events = true;
        std::ostringstream events;
        auto *old = std::cout.rdbuf(events.rdbuf());
        auto result = cli::run_mac_session(workspace, config, tools, options, idle);
        std::cout.rdbuf(old);
        options.json_events = false;
        if (result != 0)
            throw std::runtime_error("session failed");
        auto event = Json::parse(events.str());
        if (event.value("version", 0) != 1 ||
            event.value("event", std::string()) != "session_started" ||
            !fs::is_directory(event.at("path").get<std::string>()))
            throw std::runtime_error("invalid session event");
        auto generated = cli::sessions(sessions);
        if (generated.size() != 1)
            throw std::runtime_error("session not preserved");
        auto session = generated.front();
        const auto panel_args = read(root / "panel-args");
        if (panel_args.find("--session-rom\n" + (session / "gba-first.gba").string() + "\n") ==
                std::string::npos ||
            panel_args.find("--session-pid\n" + read(session / "retroarch.pid")) ==
                std::string::npos)
            throw std::runtime_error("panel did not receive launcher session identity");
        if (read(save) != "original" || read(session / "gba-first.srm") != "original" ||
            read(session / "gba-first.gba") != "abc")
            throw std::runtime_error("ROM/save isolation failed");
        if (read(session / "save-source-before.sha256") !=
            read(session / "save-source-after.sha256"))
            throw std::runtime_error("source save hash changed");
        if (read(session / "game-geometry.txt") != "240 160 2\n")
            throw std::runtime_error("game geometry incorrect");
        Json registered = {{"id", "gba-first"},
                           {"title", "First"},
                           {"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"},
                           {"interpreter", "first.lua"},
                           {"capabilities", {{"macos", {{"game_test", true}}}}}};
        fs::create_directories(root / "resources/Workspace/profile/gba/first");
        write(root / "resources/Workspace/profile/gba/first/profile.json", registered.dump());
        auto older = registered;
        older.erase("capabilities");
        write(package / "profile.json", older.dump());
        options.discard = true;
        if (!fs::exists(tools.parent_path() / "Workspace/profile/gba/first/profile.json"))
            throw std::runtime_error("packaged reference fixture missing");
        if (cli::run_mac_session(workspace, config, tools, options, idle) != 0 ||
            cli::sessions(sessions).size() != 1)
            throw std::runtime_error("matching older profile did not inherit packaged capability");
        options.discard = false;
        older["capabilities"] = {{"macos", {{"game_test", false}}}};
        write(package / "profile.json", older.dump());
        bool disabled = false;
        try {
            cli::run_mac_session(workspace, config, tools, options, idle);
        } catch (const std::exception &) {
            disabled = true;
        }
        if (!disabled || cli::sessions(sessions).size() != 1)
            throw std::runtime_error("explicitly disabled capability was accepted");
        write(package / "profile.json", registered.dump());
        bool blocked = false;
        try {
            cli::run_mac_session(workspace, config, tools, options, [] { return true; });
        } catch (const std::exception &) {
            blocked = true;
        }
        if (!blocked || cli::sessions(sessions).size() != 1)
            throw std::runtime_error("running game not blocked");
        auto saved = options.expected_profile;
        options.expected_profile = "wrong-game";
        bool wrong = false;
        try {
            cli::run_mac_session(workspace, config, tools, options, idle);
        } catch (const std::exception &) {
            wrong = true;
        }
        if (!wrong || cli::sessions(sessions).size() != 1)
            throw std::runtime_error("wrong game was accepted");
        options.expected_profile = saved;
        options.export_save = root / "export.srm";
        options.discard = true;
        if (cli::run_mac_session(workspace, config, tools, options, idle) != 0 ||
            read(options.export_save) != "original" || cli::sessions(sessions).size() != 1)
            throw std::runtime_error("export/discard failed");
        executable(tools / "retro-canvas", "exit 7\n");
        options.export_save.clear();
        options.discard = true;
        if (cli::run_mac_session(workspace, config, tools, options, idle) == 0 ||
            cli::sessions(sessions).size() != 2 || read(save) != "original")
            throw std::runtime_error("failed session not preserved");
        executable(tools / "retro-canvas", "printf changed > " + quote(save) + "\nexit 0\n");
        options.discard = false;
        bool changed = false;
        try {
            cli::run_mac_session(workspace, config, tools, options, idle);
        } catch (const std::exception &) {
            changed = true;
        }
        if (!changed || cli::sessions(sessions).size() != 3)
            throw std::runtime_error("changed source save was not detected");
        write(save, "original");
        executable(tools / "retro-canvas", "exec sleep 30\n");
        auto child = fork();
        if (child < 0)
            throw std::runtime_error("fork failed");
        if (child == 0) {
            setpgid(0, 0);
            try {
                auto result = cli::run_mac_session(workspace, config, tools, options, idle);
                _exit(result);
            } catch (...) {
                _exit(99);
            }
        }
        setpgid(child, child);
        bool ready = false;
        for (int attempt = 0; attempt < 100; ++attempt) {
            auto current = cli::sessions(sessions);
            if (current.size() == 4 && fs::exists(current.back() / "game-geometry.txt")) {
                ready = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!ready) {
            kill(-child, SIGKILL);
            waitpid(child, nullptr, 0);
            throw std::runtime_error("session did not start");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        kill(child, SIGTERM);
        int status = 0;
        bool stopped = false;
        for (int attempt = 0; attempt < 100; ++attempt) {
            if (waitpid(child, &status, WNOHANG) == child) {
                stopped = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!stopped) {
            kill(-child, SIGKILL);
            waitpid(child, nullptr, 0);
            throw std::runtime_error("session did not stop");
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 143 ||
            cli::sessions(sessions).size() != 4 || read(save) != "original")
            throw std::runtime_error("interrupted session was not safely preserved");
        fs::remove_all(root);
        std::cout << "PASS: simulated sessions, ROM identity, save isolation, export, interruption "
                     "and failure preservation\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
