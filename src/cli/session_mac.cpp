#include "session_mac.hpp"
#include "rom.hpp"
#include "sha1.hpp"
#include "sha256.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <regex>
#include <sstream>
#ifdef __APPLE__
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
#ifdef __APPLE__
namespace {
volatile std::sig_atomic_t received_signal = 0;

void on_signal(int sig) {
    received_signal = sig;
}

struct Signals {
    struct sigaction previous_int{}, previous_term{};

    Signals() {
        struct sigaction action{};
        action.sa_handler = on_signal;
        sigemptyset(&action.sa_mask);
        action.sa_flags = 0;
        if (sigaction(SIGINT, &action, &previous_int) != 0)
            throw std::runtime_error("Cannot install session signal handler.");
        if (sigaction(SIGTERM, &action, &previous_term) != 0) {
            sigaction(SIGINT, &previous_int, nullptr);
            throw std::runtime_error("Cannot install session signal handler.");
        }
        received_signal = 0;
    }

    ~Signals() {
        sigaction(SIGINT, &previous_int, nullptr);
        sigaction(SIGTERM, &previous_term, nullptr);
    }
};

std::string suffix() {
    static constexpr char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    std::random_device r;
    std::string s;
    for (int i = 0; i < 8; ++i)
        s += chars[r() % 36];
    return s;
}

std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::tm t{};
    localtime_r(&time, &t);
    auto micros =
        std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count() %
        1000000;
    std::ostringstream out;
    out << std::put_time(&t, "%Y%m%d-%H%M%S-") << std::setw(6) << std::setfill('0') << micros;
    return out.str();
}

void write(const fs::path &file, const std::string &text) {
    std::ofstream out(file, std::ios::binary);
    out << text;
    if (!out)
        throw std::runtime_error("Cannot write " + file.string());
}

std::string cfg_path(const fs::path &path) {
    auto value = path.string();
    if (value.find_first_of("\"\r\n") != std::string::npos)
        throw std::runtime_error("Session paths cannot contain quotes or line breaks.");
    return value;
}

pid_t spawn(const fs::path &program, const std::vector<std::string> &arguments,
            const fs::path &log = {}) {
    std::vector<std::string> strings{program.string()};
    strings.insert(strings.end(), arguments.begin(), arguments.end());
    std::vector<char *> argv;
    for (auto &arg : strings)
        argv.push_back(arg.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        throw std::runtime_error("Cannot prepare process.");
    int rc = 0;
    if (!log.empty()) {
        rc = posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, log.c_str(),
                                              O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (!rc)
            rc = posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    }
    pid_t pid = 0;
    if (!rc)
        rc = posix_spawn(&pid, program.c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (rc)
        throw std::runtime_error("Cannot start " + program.string() + ": " + std::to_string(rc));
    return pid;
}

int wait_process(pid_t pid) {
    int status = 0;
    if (received_signal) {
        kill(pid, SIGTERM);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        };
        return 128 + received_signal;
    }
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) {
            if (received_signal) {
                kill(pid, SIGTERM);
                while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
                };
                return 128 + received_signal;
            }
            continue;
        }
        throw std::runtime_error("Cannot wait for game process.");
    }
    return WIFEXITED(status) ? WEXITSTATUS(status)
                             : (WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1);
}

struct Child {
    pid_t pid = 0;
    bool reaped = false;

    ~Child() {
        if (pid && !reaped) {
            kill(pid, SIGTERM);
            int status = 0;
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            }
        }
    }

    int finish(bool terminate) {
        if (!pid || reaped)
            return 0;
        if (terminate) {
            int status = 0;
            auto result = waitpid(pid, &status, WNOHANG);
            if (result == pid) {
                reaped = true;
                return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
            }
            if (result < 0)
                throw std::runtime_error("Cannot inspect RetroArch process.");
            kill(pid, SIGTERM);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            };
            reaped = true;
            return 0;
        }
        int status = wait_process(pid);
        reaped = true;
        return status;
    }
};
} // namespace

int run_mac_session(const fs::path &workspace, const Json &settings, const fs::path &tools,
                    const MacSessionOptions &opt, const std::function<bool()> &busy) {
    if (opt.port < 1 || opt.port > 65535 || opt.seconds < 0 || opt.frames < 0 ||
        opt.game_scale < 1 || opt.game_scale > 16)
        throw std::runtime_error("Invalid session limits.");
    if (!fs::is_regular_file(opt.rom))
        throw std::runtime_error("Provide an extracted supported ROM.");
    if (!opt.save.empty() && !fs::is_regular_file(opt.save))
        throw std::runtime_error("Save file not found.");
    if (!opt.replay.empty() && !fs::is_regular_file(opt.replay))
        throw std::runtime_error("Replay file not found.");
    if (busy())
        throw std::runtime_error(
            "Close RetroArch or Retro Canvas before starting an isolated session.");
    auto identified = identify_rom(workspace, opt.rom, opt.expected_profile);
    if (!identified.at("matched").get<bool>())
        throw std::runtime_error("ROM SHA-1 does not match the selected game.");
    auto game = identified.at("game");
    auto id = game.at("id").get<std::string>();
    if (!game.at("has_interpreter").get<bool>())
        throw std::runtime_error("The selected game has no live memory interpreter.");
    bool snes = id.rfind("snes-", 0) == 0, gba = id.rfind("gba-", 0) == 0;
    if (!snes && !gba)
        throw std::runtime_error(
            "Live sessions are available only for supported SNES or GBA games.");
    auto path = companion::resolve_layout(workspace / "profile", id);
    std::ifstream profile_file(path.parent_path() / "profile.json");
    Json profile = Json::parse(profile_file);
    auto enabled = [](const Json &value) {
        return value.contains("capabilities") && value.at("capabilities").is_object() &&
               value.at("capabilities").contains("macos") &&
               value.at("capabilities").at("macos").is_object() &&
               value.at("capabilities").at("macos").value("game_test", false);
    };
    bool supported = enabled(profile);
    if (!profile.contains("capabilities") && profile.contains("sha1") &&
        profile.at("sha1").is_string() && profile.contains("interpreter") &&
        profile.at("interpreter").is_string()) {
        auto reference_path = tools.parent_path() / "Workspace/profile" / (snes ? "snes" : "gba") /
                              id.substr(snes ? 5 : 4) / "profile.json";
        std::ifstream reference_file(reference_path);
        if (reference_file)
            try {
                auto reference = Json::parse(reference_file);
                auto canonicalHash = reference.value("sha1", std::string()),
                     workspaceHash = profile.at("sha1").get<std::string>();
                auto lower = [](std::string &value) {
                    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
                        return static_cast<char>(std::tolower(c));
                    });
                };
                lower(canonicalHash);
                lower(workspaceHash);
                supported = reference.value("id", std::string()) == id &&
                            canonicalHash == workspaceHash &&
                            reference.value("interpreter", std::string()) ==
                                profile.at("interpreter").get<std::string>() &&
                            enabled(reference);
            } catch (const std::exception &) {
                supported = false;
            }
    }
    if (!supported)
        throw std::runtime_error("Live testing is not enabled for this game on macOS.");
    auto interpreter = profile.at("interpreter").get<std::string>();
    if (fs::path(interpreter).filename() != interpreter ||
        fs::path(interpreter).extension() != ".lua" ||
        !fs::is_regular_file(path.parent_path() / interpreter))
        throw std::runtime_error("Game interpreter is missing or invalid.");
    fs::path layout;
    if (!opt.layout.empty()) {
        layout = fs::canonical(opt.layout);
        std::ifstream in(layout);
        auto data = Json::parse(in);
        if (data.at("profile") != id)
            throw std::runtime_error("Layout profile does not match the selected ROM.");
    }
    auto retroarch = fs::path(settings.at("retroarch").get<std::string>()),
         core = fs::path(settings.at("retroarch_cores").get<std::string>()) /
                (snes ? "snes9x_libretro.dylib" : "mgba_libretro.dylib");
    if (!fs::is_regular_file(retroarch) || access(retroarch.c_str(), X_OK) != 0 ||
        !fs::is_regular_file(core) || !fs::is_regular_file(tools / "retro-canvas"))
        throw std::runtime_error("RetroArch, its matching core or Retro Canvas is missing.");
    fs::path directory = settings.at("test_sessions").get<std::string>();
    fs::create_directories(directory);
    fs::path session;
    for (int i = 0; i < 100; ++i) {
        session = directory / ("session-" + timestamp() + "-" + suffix());
        if (fs::create_directory(session))
            break;
        session.clear();
    }
    if (session.empty())
        throw std::runtime_error("Could not create isolated session.");
    auto rom_copy = session / (id + (snes ? ".sfc" : ".gba")), save_copy = session / (id + ".srm");
    auto sha = identified.at("sha1").get<std::string>();
    std::string source_save_hash;
    try {
        fs::copy_file(opt.rom, rom_copy);
        if (sha1_file(rom_copy) != sha)
            throw std::runtime_error("ROM changed while copying; session cannot start.");
        if (!opt.save.empty()) {
            source_save_hash = sha256_file(opt.save);
            fs::copy_file(opt.save, save_copy);
            if (sha256_file(save_copy) != source_save_hash)
                throw std::runtime_error("Save changed while copying; session cannot start.");
            write(session / "save-source-before.sha256", source_save_hash + "\n");
        }
        if (!opt.replay.empty())
            fs::copy_file(opt.replay, session / "input.bsv");
        write(session / "port.txt", std::to_string(opt.port) + "\n");
        write(session / "profile-id.txt", id + "\n");
        write(session / "source.txt", "ROM SHA1: " + sha + "\n");
        if (!layout.empty())
            write(session / "layout-path.txt", layout.string() + "\n");
        fs::create_directories(session / "captures");
        auto dir = cfg_path(session), cap = cfg_path(session / "captures"),
             core_options = cfg_path(session / "core-options.cfg");
        int width = snes ? 299 : 240, height = snes ? 224 : 160;
        std::ostringstream config;
        config << "network_cmd_enable = \"true\"\nnetwork_cmd_port = \"" << opt.port
               << "\"\nconfig_save_on_exit = \"false\"\n";
        for (const auto *key : {"savefile_directory", "savestate_directory", "system_directory"})
            config << key << " = \"" << dir << "\"\n";
        config << "screenshot_directory = \"" << cap << "\"\ncore_options_path = \"" << core_options
               << "\"\n";
        config << "savefiles_in_content_dir = \"false\"\nsort_savefiles_enable = "
                  "\"false\"\nsort_savefiles_by_content_enable = \"false\"\nsort_savestates_enable "
                  "= \"false\"\nsort_savestates_by_content_enable = \"false\"\nsavestate_auto_save "
                  "= \"false\"\nsavestate_auto_load = \"false\"\npause_nonactive = "
                  "\"false\"\nvideo_fullscreen = \"false\"\nvideo_windowed_fullscreen = "
                  "\"false\"\nvideo_window_save_positions = \"false\"\nvideo_windowed_position_x = "
                  "\"20\"\nvideo_windowed_position_y = \"80\"\nmenu_show_start_screen = "
                  "\"false\"\nmenu_driver = \"rgui\"\n";
        config << "input_player1_a = \"x\"\ninput_player1_b = \"z\"\ninput_player1_x = "
                  "\"s\"\ninput_player1_y = \"a\"\ninput_player1_start = "
                  "\"enter\"\ninput_player1_select = \"rshift\"\ninput_player1_l = "
                  "\"q\"\ninput_player1_r = \"w\"\n";
        config << "aspect_ratio_index = \"" << (snes ? 0 : 21)
               << "\"\nvideo_force_aspect = \"true\"\nvideo_scale = \"" << opt.game_scale
               << "\"\nvideo_scale_integer = \"" << (snes ? "false" : "true")
               << "\"\nvideo_smooth = \"false\"\nvideo_shader_enable = \"false\"\nvideo_filter = "
                  "\"\"\nvideo_windowed_position_width = \""
               << width * opt.game_scale << "\"\nvideo_windowed_position_height = \""
               << height * opt.game_scale
               << "\"\nvideo_gpu_screenshot = \"true\"\nscreenshots_in_content_dir = "
                  "\"false\"\nsort_screenshots_by_content_enable = "
                  "\"false\"\nnotification_show_screenshot = \"false\"\n";
        write(session / "retroarch.cfg", config.str());
        std::vector<std::string> args = {"-c", (session / "retroarch.cfg").string(), "-L",
                                         core.string(), rom_copy.string()};
        if (opt.frames)
            args.insert(args.end(),
                        {"--max-frames", std::to_string(opt.frames), "--max-frames-ss",
                         "--max-frames-ss-path", (session / "captures/game-final.png").string()});
        if (!opt.replay.empty())
            args.insert(args.end(), {"--play-replay", (session / "input.bsv").string()});
        Signals signals;
        Child retro;
        retro.pid = spawn(retroarch, args, session / "retroarch.log");
        write(session / "retroarch.pid", std::to_string(retro.pid) + "\n");
        write(session / "game-geometry.txt", std::to_string(width) + " " + std::to_string(height) +
                                                 " " + std::to_string(opt.game_scale) + "\n");
        std::vector<std::string> companion = {"--profile-dir",
                                              (workspace / "profile").string(),
                                              "--assets-dir",
                                              (workspace / "profile").string(),
                                              "--port",
                                              std::to_string(opt.port),
                                              "--initial-profile",
                                              id,
                                              "--session-rom",
                                              rom_copy.string(),
                                              "--session-pid",
                                              std::to_string(retro.pid),
                                              "--seconds",
                                              std::to_string(opt.seconds),
                                              "--game-pid",
                                              std::to_string(retro.pid),
                                              "--game-log",
                                              (session / "retroarch.log").string(),
                                              "--game-width",
                                              std::to_string(width),
                                              "--game-height",
                                              std::to_string(height),
                                              "--game-scale",
                                              std::to_string(opt.game_scale),
                                              "--record",
                                              (session / "companion.jsonl").string(),
                                              "--capture-dir",
                                              (session / "captures").string()};
        if (!layout.empty())
            companion.insert(companion.end(), {"--layout", layout.string()});
        Child panel;
        panel.pid = spawn(tools / "retro-canvas", companion, session / "panel.log");
        if (opt.json_events)
            std::cout << Json{{"version", 1},
                              {"event", "session_started"},
                              {"path", session.string()}}
                             .dump()
                      << std::endl;
        else
            std::cout << "Isolated session: " << session.string() << std::endl;
        int status = panel.finish(false);
        if (retro.finish(true) != 0)
            status = 1;
        for (const auto *name : {"Snes9x", "mGBA"}) {
            std::error_code ignored;
            auto path = session / name;
            if (!fs::is_symlink(path, ignored) && fs::is_directory(path, ignored))
                fs::remove(path, ignored);
        }
        if (!opt.save.empty()) {
            auto after = sha256_file(opt.save);
            write(session / "save-source-after.sha256", after + "\n");
            if (after != source_save_hash)
                throw std::runtime_error("Source save changed; session was preserved.");
        }
        if (status == 0 && !opt.export_save.empty()) {
            fs::copy_file(save_copy, opt.export_save, fs::copy_options::none);
            std::cout << "Save exported to: " << opt.export_save.string() << '\n';
        }
        if (status == 0 && opt.discard) {
            fs::remove_all(session);
            std::cout << "Session cleaned; temporary progress and captures were discarded unless "
                         "exported.\n";
        } else
            std::cerr << "Session preserved: " << session.string() << '\n';
        return status;
    } catch (...) {
        std::cerr << "Session preserved: " << session.string() << '\n';
        throw;
    }
}
#else
int run_mac_session(const fs::path &, const Json &, const fs::path &, const MacSessionOptions &,
                    const std::function<bool()> &) {
    throw std::runtime_error("Mac game sessions are available only on macOS.");
}
#endif
} // namespace cli
