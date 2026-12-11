#include "capture_mac.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
namespace fs = std::filesystem;
using companion::Json;

namespace {
void write(const fs::path &path, const std::string &contents) {
    std::ofstream file(path, std::ios::binary);
    file << contents;
    if (!file)
        throw std::runtime_error("write failed");
}

std::string quote(const fs::path &path) {
    std::string s = "'";
    for (auto c : path.string())
        s += c == '\'' ? "'\\''" : std::string(1, c);
    return s + "'";
}

void png(const fs::path &path, int w, int h) {
    unsigned char b[24] = {137, 80,  78,  71,  13, 10, 26, 10, 0, 0, 0, 13,
                           'I', 'H', 'D', 'R', 0,  0,  0,  0,  0, 0, 0, 0};
    for (int i = 0; i < 4; ++i) {
        b[16 + i] = static_cast<unsigned char>(static_cast<unsigned>(w) >> (24 - i * 8));
        b[20 + i] = static_cast<unsigned char>(static_cast<unsigned>(h) >> (24 - i * 8));
    }
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<char *>(b), 24);
}

void executable(const fs::path &path, const std::string &script) {
    write(path, "#!/bin/sh\nset -e\n" + script);
    fs::permissions(path, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                              fs::perms::others_read | fs::perms::others_exec);
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro capture test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto workspace = root / "workspace", tools = root / "tools", sessions = root / "sessions",
             screenshots = root / "screenshots";
        auto active = sessions / "session-20260101-120000-123456-abcdefgh";
        auto newer = sessions / "session-20260102-120000-123456-abcdefgh";
        fs::create_directories(active / "captures");
        fs::create_directories(newer);
        fs::create_directories(tools);
        fs::create_directories(workspace);
        write(active / "port.txt", "55357\n");
        write(active / "game-geometry.txt", "240 160 1\n");
        write(active / "profile-id.txt", "gba-first\n");
        write(active / "retroarch.pid", "123\n");
        write(active / "gba-first.gba", "rom");
        png(root / "game.png", 240, 160);
        png(root / "panel.png", 320, 240);
        auto retroarch = root / "RetroArch";
        executable(retroarch, "cp " + quote(root / "game.png") + " " +
                                  quote(active / "captures/game.png") + "\n");
        executable(tools / "retro-canvas",
                   "printf '%s\\n' \"$@\" > " + quote(root / "capture-args") +
                       "\nwhile [ \"$#\" -gt 0 ]; do if [ \"$1\" = --capture-dir ]; then mkdir -p "
                       "\"$2\"; cp " +
                       quote(root / "panel.png") +
                       " \"$2/panel.png\"; exit 0; fi; shift; done; exit 1\n");
        executable(tools / "screenshot-logical-size", "cp \"$1\" \"$2\"\n");
        Json settings = {{"retroarch", retroarch.string()},
                         {"test_sessions", sessions.string()},
                         {"screenshots", screenshots.string()}};
        cli::capture_mac(workspace, settings, tools, active);
        {
            std::ifstream in(root / "capture-args");
            std::string args((std::istreambuf_iterator<char>(in)), {});
            if (args.find("--hidden\n") == std::string::npos)
                throw std::runtime_error("capture panel must be hidden");
            if (args.find("--session-rom\n" + (active / "gba-first.gba").string() + "\n") ==
                    std::string::npos ||
                args.find("--session-pid\n123\n") == std::string::npos)
                throw std::runtime_error("capture panel did not receive session identity");
        }
        int top = 0, bottom = 0, scratch = 0;
        for (const auto &item : fs::directory_iterator(screenshots)) {
            auto name = item.path().filename().string();
            if (name.find("-top.png") != std::string::npos)
                ++top;
            if (name.find("-bottom.png") != std::string::npos)
                ++bottom;
            if (name.find(".screenshot.") == 0)
                ++scratch;
        }
        if (top != 1 || bottom != 1 || scratch)
            throw std::runtime_error("incorrect screenshot files or leftover temporary directory");
        std::ostringstream events;
        auto *old = std::cout.rdbuf(events.rdbuf());
        cli::capture_mac(workspace, settings, tools, active, true);
        std::cout.rdbuf(old);
        auto event = Json::parse(events.str());
        if (event.value("version", 0) != 1 ||
            event.value("event", std::string()) != "capture_complete" ||
            !fs::is_regular_file(event.at("top").get<std::string>()) ||
            !fs::is_regular_file(event.at("bottom").get<std::string>()))
            throw std::runtime_error("invalid capture event");
        bool failed = false;
        try {
            cli::capture_mac(workspace, settings, tools, newer);
        } catch (const std::exception &) {
            failed = true;
        }
        if (!failed)
            throw std::runtime_error("capture accepted invalid session");
        fs::remove_all(root);
        std::cout << "PASS: simulated Mac session capture, explicit session and cleanup\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
