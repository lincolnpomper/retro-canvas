#include "capture_mac.hpp"
#include "sessions.hpp"
#include <algorithm>
#include <chrono>
#include <cerrno>
#include <ctime>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <regex>
#include <sstream>
#include <thread>
#ifdef __APPLE__
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
#ifdef __APPLE__
namespace {
std::string read_text(const fs::path &file, bool required = true) {
    std::ifstream in(file);
    if (!in) {
        if (required)
            throw std::runtime_error("Cannot read " + file.string());
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(in), {});
}

std::string line(const fs::path &file) {
    auto s = read_text(file);
    auto end = s.find_first_of("\r\n");
    return s.substr(0, end);
}

void execute(const fs::path &program, const std::vector<std::string> &args) {
    std::string name = program.string();
    std::vector<std::string> all{name};
    all.insert(all.end(), args.begin(), args.end());
    std::vector<char *> argv;
    for (auto &arg : all)
        argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid = 0;
    int rc = posix_spawn(&pid, name.c_str(), nullptr, nullptr, argv.data(), environ);
    if (rc)
        throw std::runtime_error("Could not start " + name + ": " + std::to_string(rc));
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            throw std::runtime_error("Could not wait for " + name);
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("Command failed: " + name);
}

using FileState = std::pair<fs::file_time_type, uintmax_t>;

std::map<fs::path, FileState> files(const fs::path &folder) {
    std::map<fs::path, FileState> result;
    for (const auto &entry : fs::directory_iterator(folder)) {
        std::error_code ec;
        if (entry.path().extension() != ".png" || !entry.is_regular_file(ec) || ec)
            continue;
        auto time = entry.last_write_time(ec);
        if (ec)
            continue;
        auto size = entry.file_size(ec);
        if (!ec)
            result.emplace(entry.path(), FileState{time, size});
    }
    return result;
}

fs::path latest(const std::map<fs::path, FileState> &found) {
    if (found.empty())
        throw std::runtime_error("No PNG screenshot was produced.");
    return std::max_element(found.begin(), found.end(),
                            [](const auto &a, const auto &b) {
                                return a.second.first < b.second.first ||
                                       (a.second.first == b.second.first && a.first < b.first);
                            })
        ->first;
}

std::pair<int, int> dimensions(const fs::path &path) {
    unsigned char b[24]{};
    std::ifstream in(path, std::ios::binary);
    in.read(reinterpret_cast<char *>(b), 24);
    const unsigned char sig[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (in.gcount() != 24 || !std::equal(sig, sig + 8, b) || b[12] != 'I' || b[13] != 'H' ||
        b[14] != 'D' || b[15] != 'R')
        throw std::runtime_error("Invalid PNG: " + path.string());
    auto get = [&](int i) {
        return (uint32_t(b[i]) << 24) | (uint32_t(b[i + 1]) << 16) | (uint32_t(b[i + 2]) << 8) |
               b[i + 3];
    };
    auto w = get(16), h = get(20);
    if (!w || !h || w > 32768 || h > 32768)
        throw std::runtime_error("Invalid screenshot dimensions.");
    return {static_cast<int>(w), static_cast<int>(h)};
}

struct Scratch {
    fs::path path;

    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

std::string suffix() {
    static constexpr char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    std::random_device random;
    std::string value;
    for (int i = 0; i < 8; ++i)
        value += chars[random() % 36];
    return value;
}

std::string timestamp() {
    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm t{};
    localtime_r(&now, &t);
    std::ostringstream out;
    out << std::put_time(&t, "%Y%m%d-%H%M%S");
    return out.str();
}
} // namespace

void capture_mac(const fs::path &workspace, const Json &settings, const fs::path &tools,
                 fs::path session, bool json) {
    fs::path session_root = settings.at("test_sessions").get<std::string>();
    if (session.empty()) {
        auto existing = sessions(session_root);
        if (existing.empty())
            throw std::runtime_error("No test session available.");
        session = existing.back();
    }
    if (!fs::is_directory(session) || !fs::is_regular_file(session / "port.txt") ||
        !fs::is_directory(session / "captures"))
        throw std::runtime_error("Session is unavailable or missing capture data.");
    auto port = line(session / "port.txt");
    if (!std::regex_match(port, std::regex("[0-9]{1,5}")) || std::stoi(port) < 1 ||
        std::stoi(port) > 65535)
        throw std::runtime_error("Invalid session port.");
    int game_width = 0, game_height = 0, game_scale = 0;
    std::istringstream geometry(read_text(session / "game-geometry.txt"));
    geometry >> game_width >> game_height >> game_scale;
    if (!geometry || game_width < 1 || game_height < 1 || game_scale < 1 || game_scale > 16)
        throw std::runtime_error("Invalid session geometry.");
    fs::path screenshots = settings.at("screenshots").get<std::string>();
    fs::create_directories(screenshots);
    std::string unique;
    Scratch scratch;
    for (int n = 0; n < 100; ++n) {
        unique = suffix();
        scratch.path = screenshots / (".screenshot." + unique);
        if (fs::create_directory(scratch.path))
            break;
        scratch.path.clear();
    }
    if (scratch.path.empty())
        throw std::runtime_error("Could not create screenshot workspace.");
    auto before = files(session / "captures");
    execute(settings.at("retroarch").get<std::string>(),
            {"--command", "SCREENSHOT;127.0.0.1;" + port});
    std::vector<std::string> args = {"--hidden",
                                     "--port",
                                     port,
                                     "--seconds",
                                     "2",
                                     "--profile-dir",
                                     (workspace / "profile").string(),
                                     "--assets-dir",
                                     (workspace / "profile").string(),
                                     "--capture-dir",
                                     (scratch.path / "panel").string()};
    if (fs::is_regular_file(session / "profile-id.txt")) {
        args.push_back("--initial-profile");
        args.push_back(line(session / "profile-id.txt"));
    }
    if (fs::is_regular_file(session / "layout-path.txt")) {
        args.push_back("--layout");
        args.push_back(line(session / "layout-path.txt"));
    }
    if (fs::is_regular_file(session / "retroarch.pid")) {
        auto pid = line(session / "retroarch.pid");
        if (!std::regex_match(pid, std::regex("[0-9]+")))
            throw std::runtime_error("Invalid session process ID.");
        args.insert(args.end(),
                    {"--game-scale", std::to_string(game_scale), "--game-pid", pid, "--game-log",
                     (session / "retroarch.log").string(), "--game-width",
                     std::to_string(game_width), "--game-height", std::to_string(game_height)});
        if (fs::is_regular_file(session / "profile-id.txt")) {
            const auto id = line(session / "profile-id.txt");
            if (!std::regex_match(id, std::regex("[a-z0-9-]+")))
                throw std::runtime_error("Invalid session profile ID.");
            auto rom = session / (id + (id.rfind("snes-", 0) == 0 ? ".sfc" : ".gba"));
            if (fs::is_regular_file(rom))
                args.insert(args.end(), {"--session-rom", rom.string(), "--session-pid", pid});
        }
    }
    execute(tools / "retro-canvas", args);
    std::map<fs::path, FileState> changed;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    do {
        for (auto &[path, state] : files(session / "captures")) {
            auto previous = before.find(path);
            if (previous == before.end() || previous->second != state)
                changed.emplace(path, state);
        }
        if (!changed.empty())
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    } while (std::chrono::steady_clock::now() < deadline);
    if (changed.empty())
        throw std::runtime_error("RetroArch did not produce a new screenshot.");
    fs::copy_file(latest(changed), scratch.path / "top.png");
    fs::copy_file(latest(files(scratch.path / "panel")), scratch.path / "bottom.png");
    auto log = read_text(session / "retroarch.log", false);
    const std::regex pattern("Created [0-9]+ swapchain images with size \\(([0-9]+), ([0-9]+)\\) "
                             "and contents scale ([0-9.]+)");
    std::sregex_iterator it(log.begin(), log.end(), pattern), end;
    double backing = 0;
    for (; it != end; ++it) {
        double sw = std::stod((*it)[1]), sh = std::stod((*it)[2]), density = std::stod((*it)[3]);
        if (density > 0 && std::isfinite(density)) {
            backing = density;
            game_scale = std::max(
                1, std::min(16, static_cast<int>(std::floor(std::min(sw / density / game_width,
                                                                     sh / density / game_height) +
                                                            0.001))));
        }
    }
    auto panel = dimensions(scratch.path / "bottom.png");
    int logical_width = 320 * game_scale, logical_height = 240 * game_scale;
    auto panel_backing = static_cast<double>(panel.first) / logical_width;
    if (panel_backing < 1 ||
        std::abs(static_cast<double>(panel.second) / logical_height - panel_backing) > 0.01)
        throw std::runtime_error("Cannot determine Canvas display density.");
    if (backing == 0) {
        backing = panel_backing;
        std::cerr
            << "RetroArch display density not recorded; assuming it matches the Canvas display.\n";
    }
    auto top = dimensions(scratch.path / "top.png");
    auto top_width = static_cast<int>(std::nearbyint(top.first / backing)),
         top_height = static_cast<int>(std::nearbyint(top.second / backing));
    if (top_width < 1 || top_height < 1)
        throw std::runtime_error("Invalid logical screenshot dimensions.");
    execute(tools / "screenshot-logical-size",
            {(scratch.path / "top.png").string(), (scratch.path / "top-final.png").string(),
             std::to_string(top_width), std::to_string(top_height)});
    execute(tools / "screenshot-logical-size",
            {(scratch.path / "bottom.png").string(), (scratch.path / "bottom-final.png").string(),
             std::to_string(logical_width), std::to_string(logical_height)});
    auto prefix = "screenshot-" + timestamp() + "-" + unique;
    auto output_top = screenshots / (prefix + "-top.png"),
         output_bottom = screenshots / (prefix + "-bottom.png");
    fs::copy_file(scratch.path / "top-final.png", output_top);
    try {
        fs::copy_file(scratch.path / "bottom-final.png", output_bottom);
    } catch (...) {
        std::error_code ignored;
        fs::remove(output_top, ignored);
        throw;
    }
    if (json)
        std::cout << Json{{"version", 1},
                          {"event", "capture_complete"},
                          {"top", output_top.string()},
                          {"bottom", output_bottom.string()}}
                         .dump()
                  << '\n';
    else
        std::cout << output_top.string() << '\n' << output_bottom.string() << '\n';
}
#else
void capture_mac(const fs::path &, const Json &, const fs::path &, fs::path, bool) {
    throw std::runtime_error("Mac screenshots are available only on macOS.");
}
#endif
} // namespace cli
