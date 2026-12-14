#include "console_rom.hpp"
#include "console_device.hpp"
#include "sha256.hpp"
#include "layout.hpp"
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#ifdef __linux__
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#ifndef RETRO_CONSOLE_TESTING
#include "../app/session_channel_linux.hpp"
#endif
#endif
namespace fs = std::filesystem;
using companion::Json;
#ifdef __linux__
namespace {
#ifdef RETRO_CONSOLE_TESTING
fs::path system_path(const std::string &path) {
    const char *root = std::getenv("RETRO_CONSOLE_TEST_ROOT");
    if (!root)
        throw std::runtime_error("Missing test root.");
    return fs::path(root) / fs::path(path).relative_path();
}
#else
fs::path system_path(const std::string &path) {
    return path;
}
#endif
volatile std::sig_atomic_t stopped = 0;

void on_signal(int) {
    stopped = 1;
}

Json read_json(const fs::path &p) {
    std::ifstream f(p);
    if (!f)
        throw std::runtime_error("Cannot read " + p.string());
    return Json::parse(f);
}

void write_file(const fs::path &p, const std::string &s) {
    std::ofstream f(p);
    f << s;
    if (!f)
        throw std::runtime_error("Cannot write " + p.string());
}

struct Child {
    pid_t pid = -1;
    int status = 0;

    bool running() {
        if (pid < 0)
            return false;
        auto n = waitpid(pid, &status, WNOHANG);
        if (n == 0)
            return true;
        if (n == pid || (n < 0 && errno == ECHILD)) {
            pid = -1;
            return false;
        }
        throw std::runtime_error("Cannot monitor child process.");
    }

    void stop() {
        if (pid < 0)
            return;
        kill(pid, SIGTERM);
        for (int i = 0; i < 40 && running(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (pid >= 0) {
            kill(pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            }
            pid = -1;
        }
    }

    ~Child() {
        try {
            stop();
        } catch (...) {
        }
    }
};

std::vector<char *> argv_for(std::vector<std::string> &args) {
    std::vector<char *> argv;
    for (auto &a : args)
        argv.push_back(a.data());
    argv.push_back(nullptr);
    return argv;
}

pid_t spawn(std::vector<std::string> args, const fs::path &log, const fs::path &directory = {}) {
    auto argv = argv_for(args);
    auto pid = fork();
    if (pid < 0)
        throw std::runtime_error("Cannot start " + args[0]);
    if (pid == 0) {
        if (!directory.empty() && chdir(directory.c_str()) != 0)
            _exit(126);
        int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600);
        if (fd < 0)
            _exit(126);
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        close(fd);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    return pid;
}

std::string command(std::vector<std::string> args) {
    int fds[2];
    if (pipe(fds))
        throw std::runtime_error("Cannot create command pipe.");
    auto argv = argv_for(args);
    auto pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        throw std::runtime_error("Cannot start command.");
    }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    close(fds[1]);
    std::string output;
    char buf[4096];
    ssize_t n;
    while ((n = read(fds[0], buf, sizeof(buf))) > 0) {
        output.append(buf, static_cast<size_t>(n));
        if (output.size() > 16U * 1024 * 1024) {
            kill(pid, SIGKILL);
            break;
        }
    }
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    if (n < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("Command failed: " + args[0]);
    return output;
}

Json sway(const std::vector<std::string> &args) {
    auto a = std::vector<std::string>{"swaymsg"};
    a.insert(a.end(), args.begin(), args.end());
    return Json::parse(command(a));
}

void sway_action(const std::string &s) {
    auto result = sway({s});
    if (!result.is_array() || result.empty())
        throw std::runtime_error("Invalid sway response.");
    for (const auto &item : result)
        if (!item.value("success", false))
            throw std::runtime_error("Sway command failed: " + s);
}

void walk(const Json &n, const std::function<void(const Json &)> &visit) {
    if (!n.is_object())
        return;
    visit(n);
    for (const auto *key : {"nodes", "floating_nodes"})
        if (n.contains(key) && n[key].is_array())
            for (const auto &child : n[key])
                walk(child, visit);
}

bool has_pid(const Json &tree, pid_t pid) {
    bool found = false;
    walk(tree, [&](const Json &n) {
        if (n.value("pid", Json()).is_number_integer() && n["pid"].get<int>() == pid)
            found = true;
    });
    return found;
}

int fullscreen(const Json &tree) {
    int mode = 0, count = 0;
    walk(tree, [&](const Json &n) {
        if (n.value("app_id", Json()).is_string() && n["app_id"] == "emulationstation") {
            ++count;
            mode = n.value("fullscreen_mode", 0);
        }
    });
    if (count > 1)
        throw std::runtime_error("Multiple EmulationStation windows found.");
    return mode;
}

bool retroarch_running() {
    for (const auto &entry : fs::directory_iterator(system_path("/proc"))) {
        auto name = entry.path().filename().string();
        if (name.empty() || name.find_first_not_of("0123456789") != std::string::npos)
            continue;
        std::ifstream f(entry.path() / "comm");
        std::string comm;
        std::getline(f, comm);
        if (comm == "retroarch" || comm == "RetroArch")
            return true;
    }
    return false;
}

struct Lease {
    fs::path path;
    bool owned = false;

    ~Lease() {
        if (owned) {
            std::error_code ec;
            fs::remove(path, ec);
        }
    }
};

std::string retroarch_config(const fs::path &session, bool gba, bool original) {
    auto d = session.string();
    if (d.find_first_of("\"\r\n") != std::string::npos)
        throw std::runtime_error("Invalid session directory.");
    return "network_cmd_enable = \"true\"\nnetwork_cmd_port = \"55367\"\nconfig_save_on_exit = "
           "\"false\"\n"
           "savefile_directory = \"" +
           d + "\"\nsavestate_directory = \"" + d + "\"\nsystem_directory = \"" + d +
           "\"\nscreenshot_directory = \"" + d + "/captures\"\ncore_options_path = \"" + d +
           "/core-options.cfg\"\n"
           "savefiles_in_content_dir = \"false\"\nsort_savefiles_enable = "
           "\"false\"\nsort_savefiles_by_content_enable = \"false\"\nsort_savestates_enable = "
           "\"false\"\nsort_savestates_by_content_enable = \"false\"\nsavestate_auto_save = "
           "\"false\"\nsavestate_auto_load = \"false\"\npause_nonactive = \"false\"\n"
           "video_driver = \"gl\"\nvideo_context_driver = \"wayland\"\nvideo_fullscreen = "
           "\"false\"\nvideo_windowed_fullscreen = \"false\"\nvideo_window_save_positions = "
           "\"false\"\nvideo_windowed_position_width = \"" +
           (original ? std::string("640") : std::string("1024")) +
           "\"\nvideo_windowed_position_height = \"" +
           (original ? std::string("480") : std::string("768")) + "\"\naspect_ratio_index = \"" +
           (gba ? std::string("21") : std::string("0")) + "\"\n" +
           (gba ? (original ? std::string("video_scale = \"2\"\n")
                            : std::string("video_scale = \"4\"\n"))
                : std::string()) +
           "video_force_aspect = \"true\"\nvideo_scale_integer = \"true\"\nvideo_smooth = "
           "\"false\"\nvideo_shader_enable = \"false\"\nvideo_filter = \"\"\nvideo_gpu_screenshot "
           "= \"false\"\nscreenshots_in_content_dir = "
           "\"false\"\nsort_screenshots_by_content_enable = \"false\"\n"
           "menu_show_start_screen = \"false\"\nmenu_driver = \"rgui\"\ncheevos_enable = "
           "\"false\"\nhistory_list_enable = \"false\"\naudio_enable = \"true\"\naudio_driver = "
           "\"alsathread\"\ninput_driver = \"udev\"\ninput_joypad_driver = "
           "\"udev\"\njoypad_autoconfig_dir = \"/tmp/joypads\"\ninput_autodetect_enable = "
           "\"true\"\ninput_player1_a = \"x\"\ninput_player1_b = \"z\"\ninput_player1_x = "
           "\"s\"\ninput_player1_y = \"a\"\ninput_player1_start = \"enter\"\ninput_player1_select "
           "= \"rshift\"\ninput_player1_l = \"q\"\ninput_player1_r = "
           "\"w\"\ninput_enable_hotkey_btn = \"10\"\ninput_exit_emulator_btn = "
           "\"9\"\ninput_menu_toggle_btn = \"2\"\n";
}

void run(const fs::path &config) {
    auto root = fs::canonical(config).parent_path();
    auto j = read_json(config);
    auto game = j.at("game").get<std::string>();
    const auto device = j.value("device", std::string("rg-ds-plus"));
    if (device != "rg-ds" && device != "rg-ds-plus")
        throw std::runtime_error("Unsupported console model.");
    const bool original = device == "rg-ds";
    auto rom = fs::path(j.at("rom").get<std::string>()),
         core = fs::path(j.at("core").get<std::string>());
    auto layout = companion::resolve_layout(root / "profile", game);
    auto profile = read_json(layout.parent_path() / "profile.json");
    auto sha = profile.at("sha1").get<std::string>();
    auto ext = game.rfind("gba-", 0) == 0 ? "gba" : "sfc";
    if (!fs::is_regular_file(core) || !fs::is_regular_file(root / "bin/retro-canvas"))
        throw std::runtime_error("Game core or renderer is missing.");
    fs::path save;
    if (j.contains("save") && !j["save"].is_null()) {
        save = j["save"].get<std::string>();
        if (!fs::is_regular_file(save))
            throw std::runtime_error("Source save is missing.");
    }
    if (retroarch_running())
        throw std::runtime_error("RetroArch is already running.");
    Lease lease{system_path("/run/lowerdeck.pid")};
    int lease_fd = open(lease.path.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0644);
    if (lease_fd < 0)
        throw std::runtime_error("Existing lowerdeck lease; cannot start a competing panel.");
    lease.owned = true;
    close(lease_fd);
    auto runtime = system_path("/run/0-runtime-dir");
    setenv("XDG_RUNTIME_DIR", runtime.c_str(), 1);
    setenv("WAYLAND_DISPLAY", "wayland-1", 1);
    for (const auto &e : fs::directory_iterator(runtime))
        if (e.path().filename().string().rfind("sway-ipc", 0) == 0 &&
            fs::is_socket(e.symlink_status())) {
            setenv("SWAYSOCK", e.path().c_str(), 1);
            break;
        }
    cli::validate_console_displays(sway({"-t", "get_outputs"}), device);
    auto runs = root / "runs";
    fs::create_directories(runs);
    std::string pattern = (runs / "live-XXXXXXXX").string();
    std::vector<char> temp(pattern.begin(), pattern.end());
    temp.push_back('\0');
    auto *created = mkdtemp(temp.data());
    if (!created)
        throw std::runtime_error("Cannot create isolated session.");
    fs::path session(created);
    fs::create_directory(session / "captures");
    auto source_rom_hash = cli::sha256_file(rom),
         source_save_hash = save.empty() ? std::string() : cli::sha256_file(save);
    auto sessionRom = session / (game + "." + ext);
    cli::copy_console_rom(rom, sha, sessionRom);
    if (!save.empty())
        fs::copy_file(save, session / (game + ".srm"));
    write_file(session / "retroarch.cfg",
               retroarch_config(session, game.rfind("gba-", 0) == 0, original));
    write_file(runs / "latest.txt", session.string() + "\n");
    write_file(session / "profile.json", profile.dump(2) + "\n");
    std::cout << "Session: " << session << std::endl;
    int mode = fullscreen(sway({"-t", "get_tree"}));
    bool changed = false;
    Child panel, game_process;
    try {
        if (mode) {
            sway_action("[app_id=\"emulationstation\"] fullscreen disable");
            changed = true;
        }
        sway_action("focus output DSI-1");
        setenv("SDL_VIDEODRIVER", "wayland", 1);
        setenv("SDL_VIDEO_WAYLAND_WMCLASS", "lowerdeck", 1);
#ifndef RETRO_CONSOLE_TESTING
        if (unshare(CLONE_NEWNET) != 0)
            throw std::runtime_error("Cannot isolate the session network.");
        int network = socket(AF_INET, SOCK_DGRAM, 0);
        if (network < 0)
            throw std::runtime_error("Cannot open session network.");
        struct ifreq loop{};
        std::snprintf(loop.ifr_name, sizeof(loop.ifr_name), "lo");
        if (ioctl(network, SIOCGIFFLAGS, &loop) != 0) {
            close(network);
            throw std::runtime_error("Cannot inspect session loopback.");
        }
        loop.ifr_flags |= IFF_UP;
        if (ioctl(network, SIOCSIFFLAGS, &loop) != 0) {
            close(network);
            throw std::runtime_error("Cannot enable session loopback.");
        }
        close(network);
#endif
        game_process.pid =
            spawn({system_path("/usr/bin/retroarch").string(), "--verbose", "-c",
                   (session / "retroarch.cfg").string(), "-L", core.string(), sessionRom.string()},
                  session / "retroarch.log", root);
        write_file(session / "retroarch.pid", std::to_string(game_process.pid) + "\n");
        write_file(session / "port.txt", "55367\n");
#ifndef RETRO_CONSOLE_TESTING
        companion::LinuxSessionChannel channel(game_process.pid, 55367);
        bool ready = false;
        for (int i = 0; i < 300 && !stopped; ++i) {
            if (!game_process.running())
                throw std::runtime_error("RetroArch exited before its command interface opened.");
            if (channel.alive()) {
                ready = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!ready)
            throw std::runtime_error(
                "RetroArch command interface did not open in the isolated session.");
#endif
        panel.pid =
            spawn({(root / "bin/retro-canvas").string(), "--port", "55367", "--initial-profile",
                   game, "--session-rom", sessionRom.string(), "--session-pid",
                   std::to_string(game_process.pid), "--game-scale", original ? "2" : "3",
                   "--event-log", (session / "session-events.jsonl").string(), "--capture-dir",
                   (session / "captures").string()},
                  session / "companion.log", root);
        write_file(lease.path, std::to_string(panel.pid) + "\n");
        write_file(session / "companion.pid", std::to_string(panel.pid) + "\n");
        bool placed = false;
        for (int i = 0; i < 300 && !stopped; ++i) {
            if (!panel.running())
                throw std::runtime_error("Panel exited before opening a window.");
            if (has_pid(sway({"-t", "get_tree"}), panel.pid)) {
                sway_action("[pid=\"" + std::to_string(panel.pid) +
                            "\"] floating enable, border none, move container to output DSI-1, "
                            "fullscreen enable");
                placed = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!placed)
            throw std::runtime_error("Timed out waiting for panel window.");
        sway_action("focus output DSI-2");
        placed = false;
        while (!stopped && game_process.running()) {
            if (!panel.running())
                throw std::runtime_error("Panel exited while game was running.");
            if (!placed) {
                auto tree = sway({"-t", "get_tree"});
                if (has_pid(tree, panel.pid) && has_pid(tree, game_process.pid)) {
                    sway_action("[pid=\"" + std::to_string(game_process.pid) +
                                "\"] floating enable, border none, move container to output DSI-2, "
                                "fullscreen enable, focus");
                    placed = true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        if (!stopped && (!WIFEXITED(game_process.status) || WEXITSTATUS(game_process.status) != 0))
            throw std::runtime_error("RetroArch failed; see " +
                                     (session / "retroarch.log").string());
    } catch (...) {
        game_process.stop();
        panel.stop();
        if (changed) {
            try {
                sway_action(mode == 2 ? "[app_id=\"emulationstation\"] fullscreen enable global"
                                      : "[app_id=\"emulationstation\"] fullscreen enable");
                sway_action("[app_id=\"emulationstation\"] focus");
            } catch (...) {
            }
        }
        throw;
    }
    game_process.stop();
    panel.stop();
    if (changed) {
        sway_action(mode == 2 ? "[app_id=\"emulationstation\"] fullscreen enable global"
                              : "[app_id=\"emulationstation\"] fullscreen enable");
        sway_action("[app_id=\"emulationstation\"] focus");
    }
    if (cli::sha256_file(rom) != source_rom_hash ||
        (!save.empty() && cli::sha256_file(save) != source_save_hash))
        throw std::runtime_error("Source ROM or save changed during the session.");
}
} // namespace
#endif
int main(int argc, char **argv) {
    try {
#ifdef __linux__
        if (argc != 3 || std::string(argv[1]) != "--launch-config")
            throw std::runtime_error("Usage: retro-canvas-console-launcher --launch-config FILE");
#ifndef RETRO_CONSOLE_TESTING
        {
            auto logdir = fs::canonical(argv[2]).parent_path() / "runs";
            fs::create_directories(logdir);
            int fd = open((logdir / "launcher.log").c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600);
            if (fd < 0)
                throw std::runtime_error("Cannot open launcher log.");
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            close(fd);
        }
#endif
        std::signal(SIGINT, on_signal);
        std::signal(SIGTERM, on_signal);
        run(argv[2]);
        return stopped ? 130 : 0;
#else
        (void)argc;
        (void)argv;
        throw std::runtime_error("The console launcher runs on Linux only.");
#endif
    } catch (const std::exception &e) {
        std::cerr << "Console launcher: " << e.what() << '\n';
        return 1;
    }
}
