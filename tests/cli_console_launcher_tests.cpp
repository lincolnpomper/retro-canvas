#include "companion.hpp"
#include "console_device.hpp"
#include "process.hpp"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <unistd.h>
namespace fs = std::filesystem;
using companion::Json;

void write(const fs::path &p, const std::string &s) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p);
    f << s;
    if (!f)
        throw std::runtime_error("fixture write failed");
}

std::string read(const fs::path &p) {
    std::ifstream f(p);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

int main(int argc, char **argv) {
    auto name = fs::path(argv[0]).filename().string();
    if (name == "swaymsg") {
        fs::path t = std::getenv("RETRO_CONSOLE_TEST_ROOT");
        if (argc >= 3 && std::string(argv[1]) == "-t") {
            if (std::string(argv[2]) == "get_outputs") {
                if (fs::exists(t / "outputs.json")) {
                    std::cout << read(t / "outputs.json");
                    return 0;
                }
                std::cout
                    << R"([{"name":"DSI-1","active":true,"current_mode":{"width":1024,"height":768}},{"name":"DSI-2","active":true,"current_mode":{"width":1024,"height":768}}])";
                return 0;
            }
            Json tree = {
                {"app_id", "emulationstation"}, {"fullscreen_mode", 2}, {"nodes", Json::array()}};
            for (auto s : {"panel.pid", "game.pid"}) {
                auto v = read(t / s);
                if (!v.empty())
                    tree["nodes"].push_back({{"pid", std::stoi(v)}});
            }
            std::cout << tree.dump();
            return 0;
        }
        std::ofstream log(t / "sway.log", std::ios::app);
        if (argc > 1)
            log << argv[1] << '\n';
        std::cout << R"([{"success":true}])";
        return 0;
    }
    if (name == "retro-canvas" || name == "retroarch") {
        fs::path t = std::getenv("RETRO_CONSOLE_TEST_ROOT");
        write(t / (name == "retro-canvas" ? "panel.pid" : "game.pid"), std::to_string(getpid()));
        if (name == "retro-canvas") {
            std::ofstream args(t / "panel.args");
            for (int i = 1; i < argc; ++i)
                args << argv[i] << '\n';
            args.close();
            while (true)
                std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        return fs::exists(t / "fail-game") ? 5 : 0;
    }
    if (argc != 2) {
        std::cerr << "expected launcher path\n";
        return 1;
    }
    auto root = fs::temp_directory_path() /
                ("retro-launch-test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto self = fs::canonical(argv[0]), launcher = fs::absolute(argv[1]),
             deployment = root / "deployment", profile = deployment / "profile/gba/demo";
        fs::create_directories(root / "proc");
        fs::create_directories(root / "run/0-runtime-dir");
        fs::create_directories(root / "usr/bin");
        fs::create_directories(root / "fakebin");
        fs::create_directories(deployment / "bin");
        fs::create_symlink(self, root / "fakebin/swaymsg");
        fs::create_symlink(self, root / "usr/bin/retroarch");
        fs::create_symlink(self, deployment / "bin/retro-canvas");
        write(deployment / "profile/index.json",
              Json{{"version", 1},
                   {"default", "gba/demo/layout.json"},
                   {"profiles", {{"gba-demo", "gba/demo/layout.json"}}}}
                  .dump());
        write(profile / "layout.json", "{}");
        write(profile / "profile.json",
              Json{{"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"}}.dump());
        auto rom = root / "game.gba", save = root / "original.srm", core = root / "core.so";
        write(rom, "abc");
        write(save, "original save");
        write(core, "core");
        write(deployment / "launch.json", Json{{"game", "gba-demo"},
                                               {"rom", rom.string()},
                                               {"save", save.string()},
                                               {"core", core.string()}}
                                              .dump());
        setenv("RETRO_CONSOLE_TEST_ROOT", root.c_str(), 1);
        auto path =
            (root / "fakebin").string() + ":" + (std::getenv("PATH") ? std::getenv("PATH") : "");
        setenv("PATH", path.c_str(), 1);
        auto execute = [&] {
            return cli::run_process(
                {launcher.string(), "--launch-config", (deployment / "launch.json").string()});
        };
        if (execute() != 0 || read(save) != "original save" ||
            fs::exists(root / "run/lowerdeck.pid"))
            throw std::runtime_error("Successful launch or source preservation failed");
        auto latest = read(deployment / "runs/latest.txt");
        if (!latest.empty() && latest.back() == '\n')
            latest.pop_back();
        if (read(fs::path(latest) / "gba-demo.srm") != "original save" ||
            read(fs::path(latest) / "gba-demo.gba") != "abc")
            throw std::runtime_error("Session copies are missing or invalid");
        auto config = read(fs::path(latest) / "retroarch.cfg");
        if (config.find("aspect_ratio_index = \"21\"") == std::string::npos ||
            config.find("video_scale = \"4\"") == std::string::npos ||
            config.find("video_scale_integer = \"true\"") == std::string::npos)
            throw std::runtime_error("GBA integer aspect ratio or scale missing");
        auto log = read(root / "sway.log");
        if (log.find("fullscreen enable global") == std::string::npos ||
            log.find("output DSI-1") == std::string::npos ||
            log.find("output DSI-2") == std::string::npos)
            throw std::runtime_error("Displays were not restored");
        fs::remove(root / "panel.pid");
        fs::remove(root / "game.pid");
        write(deployment / "launch.json", Json{{"game", "gba-demo"},
                                               {"rom", rom.string()},
                                               {"save", save.string()},
                                               {"core", core.string()},
                                               {"device", "rg-ds"}}
                                              .dump());
        if (execute() == 0 || fs::exists(root / "panel.pid"))
            throw std::runtime_error("Wrong selected console resolution accepted");
        write(
            root / "outputs.json",
            R"([{"name":"DSI-1","active":true,"current_mode":{"width":640,"height":480}},{"name":"DSI-2","active":true,"current_mode":{"width":640,"height":480}}])");
        const auto displays = Json::parse(read(root / "outputs.json"));
        cli::validate_console_displays(displays, "rg-ds");
        bool mismatch = false;
        try {
            cli::validate_console_displays(displays, "rg-ds-plus");
        } catch (const std::exception &) {
            mismatch = true;
        }
        if (!mismatch)
            throw std::runtime_error("Install preflight accepted a mismatched console");
        if (execute() != 0 || read(save) != "original save")
            throw std::runtime_error("RG DS simulated launch failed");
        latest = read(deployment / "runs/latest.txt");
        if (!latest.empty() && latest.back() == '\n')
            latest.pop_back();
        config = read(fs::path(latest) / "retroarch.cfg");
        if (config.find("video_windowed_position_width = \"640\"") == std::string::npos ||
            config.find("video_windowed_position_height = \"480\"") == std::string::npos ||
            config.find("video_scale = \"2\"") == std::string::npos ||
            read(root / "panel.args").find("--game-scale\n2\n") == std::string::npos)
            throw std::runtime_error("RG DS resolution or scale incorrect");
        fs::remove(root / "outputs.json");
        write(deployment / "launch.json", Json{{"game", "gba-demo"},
                                               {"rom", rom.string()},
                                               {"save", save.string()},
                                               {"core", core.string()},
                                               {"device", "rg-ds-plus"}}
                                              .dump());
        fs::remove(root / "panel.pid");
        fs::remove(root / "game.pid");
        write(root / "sway.log", "");
        write(rom, "bad");
        if (execute() == 0 || fs::exists(root / "panel.pid") ||
            fs::exists(root / "run/lowerdeck.pid"))
            throw std::runtime_error("Wrong ROM started a process");
        write(rom, "abc");
        write(root / "fail-game", "");
        if (execute() == 0 || read(save) != "original save" ||
            fs::exists(root / "run/lowerdeck.pid") ||
            read(root / "sway.log").find("fullscreen enable global") == std::string::npos)
            throw std::runtime_error("Failure did not restore session");
        fs::remove(root / "fail-game");
        fs::remove(root / "panel.pid");
        fs::remove(root / "game.pid");
        write(deployment / "profile/index.json",
              Json{{"version", 1},
                   {"default", "snes/demo/layout.json"},
                   {"profiles", {{"snes-demo", "snes/demo/layout.json"}}}}
                  .dump());
        write(deployment / "profile/snes/demo/layout.json", "{}");
        write(deployment / "profile/snes/demo/profile.json",
              Json{{"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"}}.dump());
        write(deployment / "launch.json", Json{{"game", "snes-demo"},
                                               {"rom", rom.string()},
                                               {"save", save.string()},
                                               {"core", core.string()}}
                                              .dump());
        if (execute() != 0)
            throw std::runtime_error("SNES simulated launch failed");
        latest = read(deployment / "runs/latest.txt");
        if (!latest.empty() && latest.back() == '\n')
            latest.pop_back();
        config = read(fs::path(latest) / "retroarch.cfg");
        if (config.find("aspect_ratio_index = \"0\"") == std::string::npos ||
            config.find("video_scale_integer = \"true\"") == std::string::npos)
            throw std::runtime_error("SNES 4:3 aspect ratio or integer scaling missing");
        fs::remove(root / "panel.pid");
        fs::remove(root / "game.pid");
        write(
            root / "outputs.json",
            R"([{"name":"DSI-1","active":true,"current_mode":{"width":640,"height":480}},{"name":"DSI-2","active":true,"current_mode":{"width":640,"height":480}}])");
        write(deployment / "launch.json", Json{{"game", "snes-demo"},
                                               {"rom", rom.string()},
                                               {"save", save.string()},
                                               {"core", core.string()},
                                               {"device", "rg-ds"}}
                                              .dump());
        if (execute() != 0)
            throw std::runtime_error("RG DS SNES launch failed");
        latest = read(deployment / "runs/latest.txt");
        if (!latest.empty() && latest.back() == '\n')
            latest.pop_back();
        config = read(fs::path(latest) / "retroarch.cfg");
        if (config.find("aspect_ratio_index = \"0\"") == std::string::npos ||
            config.find("video_windowed_position_width = \"640\"") == std::string::npos ||
            config.find("video_scale_integer = \"true\"") == std::string::npos ||
            read(root / "panel.args").find("--game-scale\n2\n") == std::string::npos)
            throw std::runtime_error("RG DS SNES aspect ratio or scale incorrect");
        fs::remove_all(root);
        std::cout << "PASS: native launcher simulated session, ROM rejection, save isolation and "
                     "screen restoration\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
