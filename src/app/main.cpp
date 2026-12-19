#include "companion.hpp"
#include "panel.hpp"
#include "game_scale.hpp"
#include "workshop.hpp"
#include "layout.hpp"
#include "session_events.hpp"
#ifdef _WIN32
#include "session_channel_windows.hpp"
#include "capture_request.hpp"
#include "windows_arguments.hpp"
#endif
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
#include "../cli/sha1.hpp"
#endif
#ifdef __linux__
#include "session_channel_linux.hpp"
#include "../cli/console_rom.hpp"
#include "../cli/console_integration_match.hpp"
#endif
#ifdef __APPLE__
#include <libproc.h>
#include <sys/proc.h>
#endif
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

using namespace companion;

namespace {
volatile std::sig_atomic_t interrupted = 0;

void signal_handler(int) {
    interrupted = 1;
}

int integer(const std::string &text) {
    size_t used = 0;
    int value = std::stoi(text, &used);
    if (used != text.size())
        throw std::invalid_argument("invalid number: " + text);
    return value;
}
} // namespace

int main(int argc, char **argv) {
    try {
#ifdef __linux__
        if (argc == 4 && std::string(argv[1]) == "--match-console-rom") {
            auto result = cli::match_installed_profile(std::filesystem::u8path(argv[2]),
                                                       std::filesystem::u8path(argv[3]));
            if (!result)
                return 2;
            if (result->root.string().find_first_of("\r\n") != std::string::npos)
                throw std::runtime_error("Invalid installed profile path");
            std::cout << result->game << '\n'
                      << result->device << '\n'
                      << result->root.string() << '\n';
            return 0;
        }
#endif
        int port = 55357, seconds = 0, samples = 0;
        bool workshop_mode = false, headless = false, hidden = false,
             explicit_workshop_scale = false, rocknix_session = false, stock_session = false;
        int game_scale = 1, game_pid = 0, game_width = 256, game_height = 224, session_pid = 0,
            fullscreen_display = -1;
        std::filesystem::path profiles = "profile", record, captures, assets = "profile",
                              fixed_layout, validate_path, game_log, sample_file, event_log,
                              sample_data, session_rom;
        std::string workshop_profile, initial_profile;
        std::vector<std::string> arguments(argv + 1, argv + argc);
#ifdef _WIN32
        arguments = windows_utf8_arguments();
#endif
        for (size_t i = 0; i < arguments.size(); ++i) {
            std::string arg = arguments[i];
            auto next = [&]() -> std::string {
                if (++i >= arguments.size())
                    throw std::invalid_argument("missing value for " + arg);
                return arguments[i];
            };
            if (arg == "--scale") {
                game_scale = integer(next());
                explicit_workshop_scale = true;
            } else if (arg == "--game-log")
                game_log = std::filesystem::u8path(next());
            else if (arg == "--game-scale")
                game_scale = integer(next());
            else if (arg == "--game-pid")
                game_pid = integer(next());
            else if (arg == "--game-width")
                game_width = integer(next());
            else if (arg == "--game-height")
                game_height = integer(next());
            else if (arg == "--port")
                port = integer(next());
            else if (arg == "--fullscreen-display") {
                fullscreen_display = integer(next());
                if (fullscreen_display < 0 || fullscreen_display > 15)
                    throw std::invalid_argument("invalid fullscreen display index");
            } else if (arg == "--seconds")
                seconds = integer(next());
            else if (arg == "--samples")
                samples = integer(next());
            else if (arg == "--initial-profile")
                initial_profile = next();
            else if (arg == "--session-rom")
                session_rom = std::filesystem::u8path(next());
            else if (arg == "--session-pid")
                session_pid = integer(next());
            else if (arg == "--rocknix-session")
                rocknix_session = true;
            else if (arg == "--stock-session")
                stock_session = true;
            else if (arg == "--profile-dir")
                profiles = std::filesystem::u8path(next());
            else if (arg == "--record")
                record = std::filesystem::u8path(next());
            else if (arg == "--event-log")
                event_log = std::filesystem::u8path(next());
            else if (arg == "--capture-dir")
                captures = std::filesystem::u8path(next());
            else if (arg == "--assets-dir")
                assets = std::filesystem::u8path(next());
            else if (arg == "--layout")
                fixed_layout = std::filesystem::u8path(next());
            else if (arg == "--sample-data")
                sample_file = std::filesystem::u8path(next());
            else if (arg == "--sample-data-dir")
                sample_data = std::filesystem::u8path(next());
            else if (arg == "--workshop") {
                workshop_mode = true;
                workshop_profile = next();
            } else if (arg == "--validate-layout")
                validate_path = std::filesystem::u8path(next());
            else if (arg == "--demo")
                workshop_mode = true;
            else if (arg == "--headless")
                headless = true;
            else if (arg == "--hidden")
                hidden = true;
            else if (arg == "--help") {
                std::cout << "retro-canvas [--workshop PROFILE_ID] [--headless] [--port "
                             "N] [--seconds N] [--samples N]\n"
                             "  [--profile-dir DIR] [--initial-profile ID] [--record NEW.jsonl] "
                             "[--capture-dir DIR]\n"
                             "  [--assets-dir DIR] [--layout FILE] "
                             "[--sample-data FILE] [--sample-data-dir DIR]\n"
                             "  [--scale 1..6] (Workshop; default 1x; automatic reload)\n"
                             "  [--game-scale 1..16] [--game-pid PID --game-log FILE --game-width "
                             "W --game-height H]\n"
                             "  [--fullscreen-display INDEX]\n"
                             "  --validate-layout FILE (checks layout and production assets "
                             "without SDL/ROM)\n";
                return 0;
            } else
                throw std::invalid_argument("unknown option: " + arg);
        }
        if (explicit_workshop_scale && (game_scale < 1 || game_scale > 6))
            throw std::invalid_argument("workshop scale must be 1..6");
#if !defined(__linux__)
        if (rocknix_session || stock_session)
            throw std::invalid_argument("Console sessions require Linux");
#endif
        if ((rocknix_session && stock_session) ||
            ((rocknix_session || stock_session) && (session_rom.empty() || session_pid <= 0)))
            throw std::invalid_argument("Console session requires a ROM and process");
        if (game_scale < 1 || game_scale > 16 || game_pid < 0 || game_width < 1 ||
            game_height < 1 || game_width > 4096 || game_height > 4096)
            throw std::invalid_argument("invalid game scale/dimensions");
        if (port < 1 || port > 65535 || seconds < 0 || samples < 0)
            throw std::invalid_argument("invalid limits");
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);
        if (hidden && (headless || workshop_mode || captures.empty()))
            throw std::invalid_argument("hidden rendering requires a live capture directory");
        if (headless && !captures.empty())
            throw std::invalid_argument("capture requires a window");
        if (!validate_path.empty()) {
            auto layout = load_layout(validate_path, assets);
            std::cout << "Layout and assets valid: " << validate_path << '\n';
            return 0;
        }
        if (workshop_mode) {
            WorkshopOptions options;
            options.assets = assets;
            options.layout = fixed_layout;
            options.profile = workshop_profile;
            options.scale = game_scale;
            options.seconds = seconds;
            options.samples = samples;
            options.headless = headless;
            options.fullscreen_display = fullscreen_display;
            options.record = record;
            options.captures = captures;
            options.sample_file = sample_file;
            options.sample_data =
                sample_data.empty() ? workspace_sample_data_directory(".") : sample_data;
            return run_workshop(options, [] { return interrupted != 0; });
        }
        auto loaded = load_profiles(profiles);
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
        SessionEvidence evidence;
#ifdef _WIN32
        std::shared_ptr<WindowsSessionChannel> session_channel;
#endif
        if (!session_rom.empty() || session_pid) {
            if (session_rom.empty() || session_pid <= 0 || initial_profile.empty())
                throw std::invalid_argument("session ROM, process and profile are required");
            auto rom_extension = session_rom.extension().string();
            std::transform(rom_extension.begin(), rom_extension.end(), rom_extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const bool console_session = rocknix_session || stock_session;
            const bool archive_session = console_session && rom_extension == ".zip";
            const auto size = std::filesystem::file_size(session_rom);
            if (!size || size > (archive_session ? 256U : 32U) * 1024 * 1024)
                throw std::invalid_argument("invalid verified ROM size");
            Bytes verified_rom;
            if (!archive_session) {
                std::ifstream in(session_rom, std::ios::binary);
                verified_rom.resize(static_cast<size_t>(size));
                if (!in.read(reinterpret_cast<char *>(verified_rom.data()),
                             static_cast<std::streamsize>(size)))
                    throw std::runtime_error("cannot read verified session ROM");
            }
            for (const auto &profile : loaded)
                if (profile.at("id") == initial_profile) {
                    const auto system = profile.value("system", "gba");
                    if (system != "gba" && system != "snes")
                        throw std::invalid_argument("unsupported session system");
                    const std::string extension = system == "snes" ? ".sfc" : ".gba";
                    if (extension.empty() || extension.front() != '.' ||
                        extension.find_first_not_of(".abcdefghijklmnopqrstuvwxyz0123456789") !=
                            std::string::npos ||
                        (!console_session && session_rom.filename() != initial_profile + extension))
                        throw std::invalid_argument("invalid session ROM filename");
                    if (archive_session) {
#ifdef __linux__
                        cli::verify_console_single_rom(session_rom,
                                                       profile.at("sha1").get<std::string>());
#endif
                    } else if (cli::sha1_bytes(verified_rom.data(), verified_rom.size()) !=
                               profile.at("sha1"))
                        throw std::runtime_error("session ROM hash does not match profile");
                    evidence.profile = initial_profile;
                    evidence.basename =
                        console_session ? session_rom.stem().string() : initial_profile;
                    evidence.core_ids = system == "snes"
                                            ? std::vector<std::string>{"super_nes", "Snes9x"}
                                            : std::vector<std::string>{"game_boy_advance", "mGBA"};
                }
            if (evidence.profile.empty())
                throw std::runtime_error("session profile unavailable");
#ifdef _WIN32
            session_channel = std::make_shared<WindowsSessionChannel>(
                static_cast<unsigned long>(session_pid), port);
            evidence.channel_alive = [session_channel] { return session_channel->alive(); };
#elif defined(__APPLE__)
            struct proc_bsdinfo info{};
            if (proc_pidinfo(session_pid, PROC_PIDTBSDINFO, 0, &info, sizeof(info)) != sizeof(info))
                throw std::runtime_error("cannot inspect session process");
            const auto start_sec = info.pbi_start_tvsec, start_usec = info.pbi_start_tvusec;
            evidence.channel_alive = [session_pid, start_sec, start_usec] {
                struct proc_bsdinfo current{};
                return proc_pidinfo(session_pid, PROC_PIDTBSDINFO, 0, &current, sizeof(current)) ==
                           sizeof(current) &&
                       current.pbi_start_tvsec == start_sec &&
                       current.pbi_start_tvusec == start_usec && current.pbi_status != SZOMB;
            };
#else
            if (console_session) {
                const auto proc = std::filesystem::path("/proc") / std::to_string(session_pid);
                std::error_code ec;
                const auto executable = std::filesystem::read_symlink(proc / "exe", ec);
                std::ifstream args(proc / "cmdline", std::ios::binary);
                std::string arg;
                bool found_rom = false;
                while (std::getline(args, arg, '\0'))
                    if (arg == session_rom.string())
                        found_rom = true;
                const auto expected = stock_session ? "/oem/retro/retroarch" : "/usr/bin/retroarch";
                if (ec || executable != expected || !found_rom)
                    throw std::runtime_error("Console session does not match the running game");
            }
            auto channel = std::make_shared<LinuxSessionChannel>(session_pid, port, console_session,
                                                                 stock_session);
            if (console_session && !channel->alive())
                throw std::runtime_error(
                    "Console session requires a matching RetroArch UDP socket");
            evidence.channel_alive = [channel] { return channel->alive(); };
#endif
        }
#else
        if (!session_rom.empty() || session_pid)
            throw std::invalid_argument(
                "launcher-bound sessions are not yet available on this platform");
#endif
        std::string display_title = "RETRO CANVAS";
        if (!initial_profile.empty()) {
            bool found = false;
            for (const auto &profile : loaded) {
                if (profile.at("id") == initial_profile) {
                    display_title = profile.at("title").get<std::string>();
                    found = true;
                    break;
                }
            }
            if (!found) {
                // A research-only profile may have a designer layout without a live interpreter.
                // Resolve it explicitly, but keep collection limited to validated loaded profiles.
                resolve_layout(assets, initial_profile);
                display_title = initial_profile;
                std::cerr << "Research-only layout: live memory data is unavailable for "
                          << initial_profile << '\n';
            }
        }
        std::ofstream log;
        if (!record.empty()) {
            if (std::filesystem::exists(record))
                throw std::runtime_error("record already exists");
            log.open(record);
            if (!log)
                throw std::runtime_error("cannot open record");
        }
        std::ofstream event_stream;
        if (!event_log.empty()) {
            if (std::filesystem::exists(event_log))
                throw std::runtime_error("event log already exists");
            event_stream.open(event_log);
            if (!event_stream)
                throw std::runtime_error("cannot open event log");
        }
        if (!captures.empty())
            std::filesystem::create_directories(captures);
        std::unique_ptr<Panel> panel;
        if (!headless)
            panel = std::make_unique<Panel>(assets, fixed_layout, game_scale, initial_profile,
                                            hidden, fullscreen_display);
        std::atomic<int> render_scale{game_scale};
        auto scale_polled = std::chrono::steady_clock::now() - std::chrono::seconds(1);
        std::atomic<bool> running{true}, done{false};
        std::mutex mutex;
        Sample latest;
        auto updated = std::chrono::steady_clock::now();
        unsigned sequence = 0;
        const auto start = updated;
        // Network waits never block SDL's event loop. No emulator/controller/audio code here.
        std::thread worker([&] {
            try {
                UdpReader reader(port, !session_rom.empty());
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
                std::unique_ptr<SessionReader> session_reader;
                if (!evidence.profile.empty())
                    session_reader = std::make_unique<SessionReader>(reader, std::move(evidence));
                Reader &active_reader = session_reader ? static_cast<Reader &>(*session_reader)
                                                       : static_cast<Reader &>(reader);
#else
                Reader &active_reader = reader;
#endif
                TransitionRetainer retainer;
                SessionEvents events;
                unsigned count = 0;
                while (running && !interrupted) {
                    auto began = std::chrono::steady_clock::now();
                    if (seconds && began - start >= std::chrono::seconds(seconds))
                        break;
                    Sample sample = collect(active_reader, loaded);
#ifdef _WIN32
                    if (session_reader && !captures.empty())
                        process_session_capture_request(
                            captures.parent_path() / "capture-request",
                            [&session_reader] { (void)session_reader->status(); },
                            [&reader] { reader.request_screenshot(); });
#endif
                    auto now = std::chrono::steady_clock::now();
                    sample = retainer.apply(std::move(sample), now);
                    if (event_stream.is_open()) {
                        if (auto event = events.update(sample, now)) {
                            (*event)["elapsed_ms"] =
                                std::chrono::duration_cast<std::chrono::milliseconds>(now - start)
                                    .count();
                            event_stream << event->dump() << '\n';
                            event_stream.flush();
                            if (!event_stream)
                                throw std::runtime_error("event log write failed");
                        }
                    }
                    auto json = sample.json();
                    json["elapsed_ms"] =
                        std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
                    json["simulated"] = false;
                    json["render_scale"] = render_scale.load();
                    json["duration_ms"] =
                        std::chrono::duration_cast<std::chrono::milliseconds>(now - began).count();
                    if (log.is_open()) {
                        log << json.dump() << '\n';
                        log.flush();
                        if (!log)
                            throw std::runtime_error("record write failed");
                    }
                    if (headless)
                        std::cout << json.dump() << std::endl;
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        latest = std::move(sample);
                        updated = now;
                        ++sequence;
                    }
                    if (samples && ++count >= static_cast<unsigned>(samples))
                        break;
                    auto next = began + std::chrono::milliseconds(200);
                    while (running && !interrupted && std::chrono::steady_clock::now() < next)
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
            } catch (const std::exception &error) {
                std::lock_guard<std::mutex> lock(mutex);
                latest = {};
                latest.state = "ERROR";
                latest.error = error.what();
                ++sequence;
            }
            done = true;
        });
        std::set<std::string> captured;
#ifdef _WIN32
        auto capture_polled = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);
#endif
        bool failed = false;
        std::string logged_state, logged_error;
        auto log_diagnostic = [&](const Sample &sample) {
            if (sample.state == logged_state && sample.error == logged_error)
                return;
            std::cerr << "Session state: " << sample.state;
            if (!sample.error.empty())
                std::cerr << " — " << sample.error;
            std::cerr << '\n';
            logged_state = sample.state;
            logged_error = sample.error;
        };
        try {
            while (running && !interrupted) {
                Sample sample;
                unsigned generation;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    sample = latest;
                    generation = sequence;
                    // Launcher sessions serialize and pace network requests;
                    // allow enough time for a complete guarded sample.
                    const auto stale_after = session_rom.empty() ? std::chrono::milliseconds(1000)
                                                                 : std::chrono::milliseconds(2000);
                    if (std::chrono::steady_clock::now() - updated > stale_after) {
                        sample = {};
                        sample.state = "DISCONNECTED";
                        sample.error = "stale sample";
                    }
                }
                if (!sample.profile.empty())
                    display_title = sample.title;
                else
                    sample.title = display_title;
                if (generation || sample.error == "stale sample")
                    log_diagnostic(sample);
                if (sample.state == "ERROR")
                    failed = true;
                if (panel) {
                    auto now = std::chrono::steady_clock::now();
                    if ((game_pid || !game_log.empty()) &&
                        now - scale_polled >= std::chrono::milliseconds(500)) {
                        if (auto scale = game_log_scale(game_log, game_width, game_height)) {
                            if (panel->scale() != *scale)
                                std::cerr << "Game scale: " << *scale << "x\n";
                            panel->set_scale(*scale);
                            render_scale = *scale;
                        }
                        scale_polled = now;
                    }
                    if (!panel->events())
                        break;
                    panel->draw(sample);
#ifdef _WIN32
                    if (!session_rom.empty() && !captures.empty() &&
                        now - capture_polled >= std::chrono::milliseconds(100)) {
                        capture_polled = now;
                        render_capture_request(
                            captures.parent_path() / "capture-request",
                            [&panel](const auto &file) { panel->capture_snapshot(file); });
                    }
#endif
                    std::filesystem::path path;
                    if (generation && !captures.empty() && captured.insert(sample.state).second)
                        path = captures / ("panel-" + sample.state + ".png");
                    panel->capture(path);
                }
                if (done)
                    break;
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
            }
        } catch (...) {
            running = false;
            worker.join();
            throw;
        }
        running = false;
        worker.join();
        // Worker may have failed immediately before main's last snapshot.
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (latest.state == "ERROR") {
                log_diagnostic(latest);
                failed = true;
            }
        }
        return failed ? 1 : 0;
    } catch (const std::exception &error) {
        std::cerr << "Companion: " << error.what() << '\n';
        return 1;
    }
}
