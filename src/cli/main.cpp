#include "companion.hpp"
#include "layout.hpp"
#include "workshop.hpp"
#include "scaffold.hpp"
#include "validation.hpp"
#include "layout_preview.hpp"
#include "sessions.hpp"
#include "capture_mac.hpp"
#include "capture_windows.hpp"
#include "capture_console.hpp"
#include "rom.hpp"
#include "catalog.hpp"
#include "game_preferences_store.hpp"
#include "session_mac.hpp"
#include "session_windows.hpp"
#include "memory_catalog.hpp"
#include "settings.hpp"
#include "format.hpp"
#include "references.hpp"
#include "memory_import.hpp"
#include "placeholders.hpp"
#include "console_check.hpp"
#include "test_keys.hpp"
#ifdef _WIN32
#include "windows_arguments.hpp"
#endif
#include "console_prepare.hpp"
#include "console_transfer.hpp"
#include "process.hpp"
#include <random>
#include <cmath>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <algorithm>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <regex>

namespace fs = std::filesystem;
using companion::Json;

namespace {
volatile std::sig_atomic_t interrupted = 0;

void stop(int) {
    interrupted = 1;
}

#ifdef _WIN32
fs::path windows_environment_path(const wchar_t *name) {
    const auto size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size)
        throw std::runtime_error("Cannot find a required Windows environment directory.");
    std::wstring value(size, L'\0');
    const auto written = GetEnvironmentVariableW(name, value.data(), size);
    if (!written || written >= size)
        throw std::runtime_error("Cannot read a required Windows environment directory.");
    value.resize(written);
    return fs::path(value);
}
#endif

fs::path home() {
#ifdef _WIN32
    return windows_environment_path(L"USERPROFILE");
#else
    const char *value = std::getenv("HOME");
    if (!value || !*value)
        throw std::runtime_error("Cannot find the user home directory.");
    return fs::path(value);
#endif
}

fs::path settings_path() {
#ifdef _WIN32
    return windows_environment_path(L"APPDATA") / "Retro Canvas" / "settings.json";
#else
    return home() / "Library/Application Support/Retro Canvas/settings.json";
#endif
}

Json read_json(const fs::path &path) {
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("Cannot read " + path.string());
    return Json::parse(file);
}

fs::path executable_directory(const char *arg0) {
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size);
    if (_NSGetExecutablePath(buffer.data(), &size) != 0)
        throw std::runtime_error("Cannot find CLI executable.");
    (void)arg0;
    return fs::canonical(buffer.data()).parent_path();
#elif defined(_WIN32)
    (void)arg0;
    std::vector<wchar_t> path(32768);
    const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= static_cast<DWORD>(path.size()))
        throw std::runtime_error("Cannot find CLI executable.");
    return fs::path(path.data()).parent_path();
#else
    return fs::absolute(arg0).parent_path();
#endif
}

void help() {
    std::cout
        << "Retro Canvas CLI (early migration)\n"
           "Usage: retro-canvas-cli [--workspace DIR] COMMAND [OPTIONS]\n"
           "  settings [KEY]             Show shared settings\n"
           "  settings-file defaults HOME | read FILE HOME | merge FILE JSON\n"
           "  preferences read FILE      Read and validate game test preferences\n"
           "  preferences merge FILE GAME ROM SCALE [SAVE]  Print updated preferences without "
           "writing\n"
           "  memory-catalog             Print the memory catalog\n"
           "  format [--check]           Format or check C++ source files\n"
           "  memory-references --directory DIR [--verify]\n"
           "  memory-import --source DIR [--output-dir NEW_DIR]\n"
           "  mario-placeholders [--output-dir DIR]\n"
           "  console-check --game ID --binary FILE [--json]\n"
           "  console-integration --host HOST --enable|--disable|--status [--renderer FILE "
           "--script FILE]\n"
           "  console-deploy --game ID --host HOST --rom PATH [--save PATH] [--profile-only] "
           "[--device "
           "rg-ds|rg-ds-plus]\n"
           "                 [--renderer FILE --launcher FILE --installer FILE]\n"
           "  test-keys --pid PID [--hold SECONDS] KEY... (Linux console)\n"
           "  list [--json]              List registered games\n"
           "  catalog [--game GAME] --json  Read Command Center game metadata\n"
           "  validate [GAME | --layout FILE] [--json]   Check layouts and images\n"
           "  preview GAME [--layout FILE] [--sample-data FILE] --json  Resolve a layout for "
           "native previews\n"
           "  sessions list [--json] | clean [--apply]   List or delete test sessions\n"
           "  capture mac [--session DIR] | windows --session DIR | console   Capture screens\n"
           "  rom identify FILE [--expected GAME] [--json]  Check ROM SHA-1\n"
           "  game mac ROM [--expected GAME] [--save FILE] [--game-scale N]\n"
           "  game windows ROM --expected GAME --retroarch FILE --cores DIR --sessions DIR "
           "--experimental\n"
           "  new-game ID --system ID --title TITLE --initials ABC\n"
           "  workshop GAME [--scale N] [--layout FILE] [--sample-data FILE]\n"
           "                [--headless --seconds N]  Open the Workshop\n";
}

int number(const std::string &value, int low, int high) {
    size_t used = 0;
    int n = 0;
    try {
        n = std::stoi(value, &used);
    } catch (...) {
        throw std::runtime_error("Invalid number: " + value);
    }
    if (used != value.size() || n < low || n > high)
        throw std::runtime_error("Number outside allowed range: " + value);
    return n;
}
} // namespace

int main(int argc, char **argv) {
    try {
        std::vector<std::string> args(argv + 1, argv + argc);
#ifdef _WIN32
        const size_t command_index = !args.empty() && args[0] == "--workspace" ? 2 : 0;
        if (args.size() > command_index + 1 && args[command_index + 1] == "windows" &&
            (args[command_index] == "game" || args[command_index] == "capture"))
            args = companion::windows_utf8_arguments();
#endif
        if (args.empty() || args[0] == "--help" || args[0] == "-h") {
            help();
            return 0;
        }
        if (args[0] == "preferences") {
            if (args.size() == 3 && args[1] == "read") {
                std::cout << cli::read_game_preferences(fs::u8path(args[2])).dump(2) << '\n';
            } else if ((args.size() == 6 || args.size() == 7) && args[1] == "merge") {
                Json preference = {{"rom", args[4]},
                                   {"scale", number(args[5], 1, 6)},
                                   {"save", args.size() == 7 ? Json(args[6]) : Json{}}};
                std::cout << cli::merged_game_preferences(fs::u8path(args[2]), args[3], preference)
                                 .dump(2)
                          << '\n';
            } else
                throw std::runtime_error(
                    "Use preferences read FILE or preferences merge FILE GAME ROM SCALE [SAVE].");
            return 0;
        }
#ifdef _WIN32
        constexpr bool windows = true;
#else
        constexpr bool windows = false;
#endif
        if (args[0] == "settings-file") {
            if (args.size() == 3 && args[1] == "defaults") {
                std::cout << cli::settings_defaults(fs::u8path(args[2]), windows).dump(2) << '\n';
            } else if (args.size() == 4 && args[1] == "read") {
                std::cout
                    << cli::read_settings(fs::u8path(args[2]), fs::u8path(args[3]), windows).dump(2)
                    << '\n';
            } else if (args.size() == 4 && args[1] == "merge") {
                std::cout << cli::merged_settings(fs::u8path(args[2]), Json::parse(args[3])).dump(2)
                          << '\n';
            } else
                throw std::runtime_error(
                    "Use settings-file defaults HOME, read FILE HOME or merge FILE JSON.");
            return 0;
        }
        auto config = cli::read_settings(settings_path(), home(), windows);
        size_t i = 0;
        auto workspace = fs::u8path(config.at("workspace").get<std::string>());
        auto next = [&]() -> std::string {
            if (i >= args.size())
                throw std::runtime_error("Missing command argument.");
            return args[i++];
        };
        if (args[i] == "--workspace") {
            ++i;
#ifdef _WIN32
            if (args.size() > command_index + 1 && args[command_index + 1] == "windows" &&
                (args[command_index] == "game" || args[command_index] == "capture"))
                workspace = fs::u8path(next());
            else
#endif
                workspace = next();
            if (!workspace.is_absolute())
                throw std::runtime_error("Workspace path must be absolute.");
            config["workspace"] = workspace.u8string();
        }
        auto command = next();
        if (command == "settings") {
            if (i == args.size())
                std::cout << config.dump(2) << '\n';
            else {
                auto key = next();
                if (!config.contains(key))
                    throw std::runtime_error("Unknown setting: " + key);
                std::cout << config.at(key).get<std::string>() << '\n';
            }
        } else if (command == "test-keys") {
            int pid = 0;
            double hold = 0.12;
            std::vector<std::string> keys;
            while (i < args.size()) {
                auto arg = next();
                if (arg == "--pid" && pid == 0)
                    pid = number(next(), 1, 2147483647);
                else if (arg == "--hold") {
                    auto value = next();
                    size_t used = 0;
                    try {
                        hold = std::stod(value, &used);
                    } catch (...) {
                        throw std::runtime_error("Invalid hold duration.");
                    }
                    if (used != value.size() || !std::isfinite(hold) || hold < 0.01 || hold > 3.0)
                        throw std::runtime_error("Hold must be 0.01 to 3 seconds.");
                } else if (!arg.empty() && arg[0] != '-')
                    keys.push_back(arg);
                else
                    throw std::runtime_error("Use test-keys --pid PID [--hold SECONDS] KEY....");
            }
            cli::send_test_keys(pid, hold, keys);
        } else if (command == "console-integration") {
            std::string host, action;
            fs::path renderer = workspace / "build/rocknix/retro-canvas";
            fs::path script = workspace / "scripts/rocknix/retro-canvas-launch.sh";
            fs::path stock_launcher = workspace / "scripts/stock/retro-canvas-launch.sh";
            fs::path stock_manager = workspace / "scripts/stock/manage-integration.sh";
            while (i < args.size()) {
                auto option = next();
                if (option == "--host")
                    host = next();
                else if (option == "--enable" && action.empty())
                    action = "enable";
                else if (option == "--disable" && action.empty())
                    action = "disable";
                else if (option == "--status" && action.empty())
                    action = "status";
                else if (option == "--renderer")
                    renderer = fs::absolute(fs::u8path(next()));
                else if (option == "--script")
                    script = fs::absolute(fs::u8path(next()));
                else if (option == "--stock-launcher")
                    stock_launcher = fs::absolute(fs::u8path(next()));
                else if (option == "--stock-manager")
                    stock_manager = fs::absolute(fs::u8path(next()));
                else
                    throw std::runtime_error("Unknown console-integration option: " + option);
            }
            if (host.empty() || action.empty())
                throw std::runtime_error("Console host and integration action are required.");
            const auto status = cli::console_integration_status(
                host, [](const auto &arguments) { return cli::run_process(arguments); });
            const bool stock = status == cli::ConsoleIntegrationStatus::stock_enabled ||
                               status == cli::ConsoleIntegrationStatus::stock_disabled;
            if (action == "status") {
                std::cout << (status == cli::ConsoleIntegrationStatus::enabled ? "enabled"
                              : status == cli::ConsoleIntegrationStatus::stock_enabled
                                  ? "stock-enabled"
                              : status == cli::ConsoleIntegrationStatus::stock_disabled
                                  ? "stock-disabled"
                                  : "disabled")
                          << '\n';
                return 0;
            }
            std::random_device random;
            std::string version;
            static constexpr char digits[] = "0123456789abcdef";
            for (int k = 0; k < 32; ++k)
                version += digits[random() % 16];
            cli::transfer_console_integration(
                host, action, renderer, script, version,
                [](const auto &arguments) { return cli::run_process(arguments); }, stock,
                stock_launcher, stock_manager);
        } else if (command == "console-deploy") {
            std::string game, host, rom, save, device = "rg-ds-plus";
            bool profile_only = false;
            fs::path renderer = workspace / "build/rocknix/retro-canvas",
                     launcher = workspace / "build/rocknix/retro-canvas-console-launcher",
                     installer = workspace / "build/rocknix/retro-canvas-console-installer";
            while (i < args.size()) {
                auto option = next();
                if (option == "--game")
                    game = next();
                else if (option == "--host")
                    host = next();
                else if (option == "--rom")
                    rom = next();
                else if (option == "--save")
                    save = next();
                else if (option == "--device")
                    device = next();
                else if (option == "--renderer")
                    renderer = fs::absolute(fs::u8path(next()));
                else if (option == "--launcher")
                    launcher = fs::absolute(fs::u8path(next()));
                else if (option == "--installer")
                    installer = fs::absolute(fs::u8path(next()));
                else if (option == "--profile-only")
                    profile_only = true;
                else
                    throw std::runtime_error("Unknown console-deploy option: " + option);
            }
            if (game.empty() || host.empty() || (!profile_only && rom.empty()))
                throw std::runtime_error("Console host, game and ROM are required.");
            const auto console_status = cli::console_integration_status(
                host, [](const auto &arguments) { return cli::run_process(arguments); });
            const bool stock = console_status == cli::ConsoleIntegrationStatus::stock_enabled ||
                               console_status == cli::ConsoleIntegrationStatus::stock_disabled;
            std::cout << "Game: " << game << "\nConsole: " << host << " (" << device << ")\n";
            if (!profile_only)
                std::cout << "ROM: " << rom << "\nSave: " << (save.empty() ? "Not specified" : save)
                          << "\n";
            std::cout << std::flush;
            const auto core = game.rfind("gba-", 0) == 0 ? "/usr/lib/libretro/mgba_libretro.so"
                                                         : "/usr/lib/libretro/snes9x_libretro.so";
            std::random_device random;
            std::string version;
            static constexpr char digits[] = "0123456789abcdef";
            for (int k = 0; k < 32; ++k)
                version += digits[random() % 16];
            auto prepared = fs::temp_directory_path() / ("retro-canvas-deploy-" + version);

            struct Cleanup {
                fs::path path;
                bool owned = false;

                ~Cleanup() {
                    if (owned) {
                        std::error_code ec;
                        fs::remove_all(path, ec);
                    }
                }
            } cleanup{prepared};

            cli::prepare_console(workspace, game, renderer, launcher, prepared, version, rom, core,
                                 save, device, profile_only);
            cleanup.owned = true;
            {
                std::ifstream request_file(prepared / "request.json");
                const auto request = companion::Json::parse(request_file);
                std::cout << "Game title: " << request.at("title").get<std::string>() << "\n"
                          << std::flush;
            }
            cli::transfer_console(
                prepared, installer, host,
                [](const auto &arguments) { return cli::run_process(arguments); }, stock);
            std::cout << "Console deployment completed.\n";
        } else if (command == "console-check") {
            std::string game;
            fs::path binary;
            bool json = false;
            while (i < args.size()) {
                auto option = next();
                if (option == "--game" && game.empty())
                    game = next();
                else if (option == "--binary" && binary.empty())
                    binary = fs::absolute(next());
                else if (option == "--json")
                    json = true;
                else
                    throw std::runtime_error("Use console-check --game ID --binary FILE [--json].");
            }
            if (game.empty() || binary.empty())
                throw std::runtime_error("Game and Linux ARM64 binary are required.");
            auto result = cli::console_check(workspace, game, binary);
            if (json)
                std::cout << result.dump(2) << '\n';
            else
                std::cout << "Console executable, profile and catalog assets checked for " << game
                          << ". Layout, deployment and ROM have not been checked.\n";
        } else if (command == "mario-placeholders") {
            fs::path output = workspace / "profile/snes/super-mario-world/images";
            if (i < args.size() && args[i] == "--output-dir") {
                ++i;
                output = fs::absolute(next());
            }
            if (i != args.size())
                throw std::runtime_error("Use mario-placeholders [--output-dir DIR].");
            for (const auto &file : cli::mario_placeholders(output))
                std::cout << file.string() << '\n';
        } else if (command == "memory-import") {
            fs::path source, output;
            while (i < args.size()) {
                auto option = next();
                if (option == "--source" && source.empty())
                    source = fs::absolute(next());
                else if (option == "--output-dir" && output.empty())
                    output = fs::absolute(next());
                else
                    throw std::runtime_error(
                        "Use memory-import --source DIR [--output-dir NEW_DIR].");
            }
            if (source.empty())
                throw std::runtime_error("Memory source directory is required.");
            auto profiles = cli::import_memory_maps(workspace, source);
            if (output.empty())
                std::cout << profiles.dump(2) << '\n';
            else {
                cli::write_memory_maps(profiles, output);
                std::cout << "Generated profiles in " << output.string()
                          << "; review before applying.\n";
            }
        } else if (command == "memory-references") {
            fs::path directory;
            bool verify = false;
            while (i < args.size()) {
                auto option = next();
                if (option == "--directory" && directory.empty())
                    directory = fs::absolute(next());
                else if (option == "--verify")
                    verify = true;
                else
                    throw std::runtime_error("Use memory-references --directory DIR [--verify].");
            }
            if (directory.empty())
                throw std::runtime_error("Reference directory is required.");
            auto result = cli::memory_references(directory, verify);
            std::cout << (verify ? "Verified " : "Downloaded ") << result.files << " files from "
                      << result.repositories << " repositories (" << result.bytes << " bytes).\n";
        } else if (command == "format") {
            bool check = false;
            if (i < args.size() && args[i] == "--check") {
                ++i;
                check = true;
            }
            if (i != args.size())
                throw std::runtime_error("Use format [--check].");
            auto count = cli::format_cpp(workspace, check);
            std::cout << (check ? "Checked " : "Formatted ") << count << " C++ files.\n";
        } else if (command == "memory-catalog") {
            if (i != args.size())
                throw std::runtime_error("memory-catalog takes no arguments.");
            std::cout << cli::memory_catalog(workspace);
        } else if (command == "catalog") {
            std::string selected;
            bool json = false;
            while (i < args.size()) {
                auto option = next();
                if (option == "--json" && !json)
                    json = true;
                else if (option == "--game" && selected.empty()) {
                    selected = next();
                    if (selected.empty())
                        throw std::runtime_error("Expected a game ID.");
                } else
                    throw std::runtime_error("Unexpected catalog argument: " + option);
            }
            if (!json)
                throw std::runtime_error("Use catalog [--game GAME] --json.");
            std::cout << cli::game_catalog(workspace, selected).dump(2) << '\n';
        } else if (command == "list") {
            bool json = false;
            if (i < args.size() && args[i] == "--json") {
                ++i;
                json = true;
            }
            auto index = read_json(workspace / "profile/index.json");
            auto profiles = index.at("profiles");
            if (!profiles.is_object())
                throw std::runtime_error("Invalid game index.");
            if (json)
                std::cout << profiles.dump(2) << '\n';
            else
                for (auto it = profiles.begin(); it != profiles.end(); ++it)
                    std::cout << it.key() << '\n';
        } else if (command == "game") {
            auto platform = next();
            if (platform == "windows") {
                cli::WindowsSessionOptions options;
                options.rom = fs::absolute(fs::u8path(next()));
                while (i < args.size()) {
                    auto option = next();
                    if (option == "--expected")
                        options.expected = next();
                    else if (option == "--save")
                        options.save = fs::absolute(fs::u8path(next()));
                    else if (option == "--retroarch")
                        options.retroarch = fs::absolute(fs::u8path(next()));
                    else if (option == "--cores")
                        options.cores = fs::absolute(fs::u8path(next()));
                    else if (option == "--sessions")
                        options.sessions = fs::absolute(fs::u8path(next()));
                    else if (option == "--game-scale")
                        options.scale = number(next(), 1, 6);
                    else if (option == "--port")
                        options.port = number(next(), 1, 65535);
                    else if (option == "--experimental")
                        options.experimental = true;
                    else if (option == "--events-json")
                        options.json_events = true;
                    else
                        throw std::runtime_error("Unknown Windows game option: " + option);
                }
                return cli::run_windows_session(workspace, executable_directory(argv[0]), options);
            }
            if (platform != "mac")
                throw std::runtime_error("Use game mac or game windows.");
            cli::MacSessionOptions options;
            options.rom = fs::absolute(next());
            while (i < args.size()) {
                auto option = next();
                if (option == "--save")
                    options.save = fs::absolute(next());
                else if (option == "--layout")
                    options.layout = fs::absolute(next());
                else if (option == "--replay")
                    options.replay = fs::absolute(next());
                else if (option == "--export-save")
                    options.export_save = fs::absolute(next());
                else if (option == "--expected")
                    options.expected_profile = next();
                else if (option == "--seconds")
                    options.seconds = number(next(), 0, 2147483647);
                else if (option == "--frames")
                    options.frames = number(next(), 0, 2147483647);
                else if (option == "--port")
                    options.port = number(next(), 1, 65535);
                else if (option == "--game-scale")
                    options.game_scale = number(next(), 1, 16);
                else if (option == "--discard-session")
                    options.discard = true;
                else if (option == "--events-json")
                    options.json_events = true;
                else
                    throw std::runtime_error("Unknown game option: " + option);
            }
            return cli::run_mac_session(workspace, config, executable_directory(argv[0]), options,
                                        [] { return cli::game_process_running(false); });
        } else if (command == "rom") {
            if (next() != "identify")
                throw std::runtime_error("Use rom identify FILE [--expected GAME] [--json].");
            auto file = fs::absolute(next());
            std::string expected;
            bool json = false;
            while (i < args.size()) {
                auto option = next();
                if (option == "--json")
                    json = true;
                else if (option == "--expected" && expected.empty()) {
                    expected = next();
                    if (expected.empty())
                        throw std::runtime_error("Expected game ID must not be empty.");
                } else
                    throw std::runtime_error("Unknown ROM option: " + option);
            }
            auto result = cli::identify_rom(workspace, file, expected);
            if (json)
                std::cout << result.dump(2) << '\n';
            else if (result.at("matched").get<bool>())
                std::cout << "ROM matches " << result.at("game").at("id").get<std::string>()
                          << ".\n";
            else if (!expected.empty())
                std::cout << "ROM SHA-1 does not match the selected game: " << expected << ".\n";
            else
                std::cout << "ROM SHA-1 does not match a registered game.\n";
            return result.at("matched").get<bool>() ? 0 : 1;
        } else if (command == "capture") {
            auto platform = next();
            fs::path session;
            bool json = false;
            if (platform == "console") {
                std::string host;
                while (i < args.size()) {
                    auto option = next();
                    if (option == "--json")
                        json = true;
                    else if (option == "--host") {
                        host = next();
                        if (host.empty())
                            throw std::runtime_error("Console host must not be empty.");
                    } else
                        throw std::runtime_error("Use capture console [--host HOST] [--json].");
                }
                auto capture_settings = config;
                if (!host.empty())
                    capture_settings["console_host"] = host;
                cli::capture_console(capture_settings, "ssh", json);
                return 0;
            }
            if (platform != "mac" && platform != "windows")
                throw std::runtime_error("Use capture mac, capture windows or capture console.");
            while (i < args.size()) {
                auto option = next();
                if (option == "--session" && session.empty())
                    session = fs::absolute(fs::u8path(next()));
                else if (option == "--json" && !json)
                    json = true;
                else
                    throw std::runtime_error("Unknown capture option: " + option);
            }
            if (platform == "mac")
                cli::capture_mac(workspace, config, executable_directory(argv[0]), session, json);
            else {
#ifdef _WIN32
                cli::capture_windows(config, session, json);
#else
                throw std::runtime_error("Windows game capture is available only on Windows.");
#endif
            }
        } else if (command == "sessions") {
            auto operation = next();
            bool json = false, apply = false;
            std::string game;
            fs::path directory;
            while (i < args.size()) {
                auto option = next();
                if (option == "--json")
                    json = true;
                else if (option == "--apply")
                    apply = true;
                else if (option == "--game" && game.empty())
                    game = next();
                else if (option == "--directory" && directory.empty()) {
                    directory = next();
                    if (!directory.is_absolute())
                        throw std::runtime_error("Session directory must be absolute.");
                } else
                    throw std::runtime_error("Unknown sessions option: " + option);
            }
            if ((operation != "list" && operation != "clean") || (operation == "list" && apply) ||
                (operation == "clean" && (json || !game.empty() || !directory.empty())))
                throw std::runtime_error("Use sessions list [--game ID] [--directory DIR] [--json] "
                                         "or sessions clean [--apply].");
            fs::path folder = directory.empty()
                                  ? fs::u8path(config.at("test_sessions").get<std::string>())
                                  : directory;
            std::vector<fs::path> found;
            Json entries = Json::array();
            if (game.empty())
                found = cli::sessions(folder);
            else
                for (const auto &entry : cli::sessions_for_game(folder, game)) {
                    found.push_back(entry.path);
                    if (json)
                        entries.push_back({{"name", entry.path.filename().string()},
                                           {"path", entry.path.u8string()},
                                           {"has_save", entry.has_save}});
                }
            std::vector<std::string> names;
            for (const auto &path : found)
                names.push_back(path.filename().string());
            if (json && !game.empty()) {
                std::cout << Json{{"version", 1},
                                  {"directory", folder.u8string()},
                                  {"game", game},
                                  {"sessions", entries}}
                                 .dump(2)
                          << '\n';
            } else if (json)
                std::cout << Json{{"directory", folder.u8string()}, {"sessions", names}}.dump(2)
                          << '\n';
            else {
                std::cout << names.size() << " saved test sessions in " << folder.string() << ".\n";
                for (const auto &name : names)
                    std::cout << "  " << name << '\n';
                if (operation == "clean" && apply) {
                    cli::clean_sessions(folder, found, [] { return cli::game_process_running(); });
                    std::cout << "Sessions deleted. Source ROMs and saves were not modified.\n";
                } else
                    std::cout << "Preview only. sessions clean --apply deletes these sessions, "
                                 "including copied saves and progress.\n";
            }
        } else if (command == "validate") {
            std::string game;
            bool json = false;
            fs::path explicit_layout;
            while (i < args.size()) {
                auto arg = next();
                if (arg == "--json")
                    json = true;
                else if (arg == "--layout" && explicit_layout.empty())
                    explicit_layout = fs::absolute(next());
                else if (game.empty() && !arg.empty() && arg[0] != '-')
                    game = arg;
                else
                    throw std::runtime_error("Unexpected validation argument: " + arg);
            }
            if (!game.empty() && !explicit_layout.empty())
                throw std::runtime_error("Choose a game or --layout, not both.");
            std::vector<std::string> games;
            if (!explicit_layout.empty())
                games.push_back("");
            else if (!game.empty())
                games.push_back(game);
            else {
                auto index = read_json(workspace / "profile/index.json");
                if (!index.at("profiles").is_object())
                    throw std::runtime_error("Invalid game index.");
                for (auto it = index.at("profiles").begin(); it != index.at("profiles").end(); ++it)
                    games.push_back(it.key());
                if (games.empty())
                    throw std::runtime_error("No registered games.");
            }
            Json reports = Json::array();
            int status = 0;
            for (const auto &id : games) {
                fs::path path;
                try {
                    path = explicit_layout.empty()
                               ? companion::resolve_layout(workspace / "profile", id)
                               : explicit_layout;
                    auto report = cli::validate_layout(workspace, path);
                    for (const auto &issue : report.at("issues"))
                        status = std::max(status, issue.at("kind") == "invalid_layout" ? 2 : 1);
                    reports.push_back(std::move(report));
                } catch (const std::exception &error) {
                    status = 2;
                    reports.push_back(
                        {{"layout", path.empty() ? id : path.string()}, {"error", error.what()}});
                }
            }
            if (json)
                std::cout << Json{{"ok", status == 0}, {"layouts", reports}}.dump(2) << '\n';
            else {
                for (const auto &report : reports) {
                    if (report.contains("error"))
                        std::cout << "ERROR " << report.at("layout").get<std::string>() << ": "
                                  << report.at("error").get<std::string>() << '\n';
                    else {
                        std::cout << (report.at("issues").empty() ? "PASS " : "FAIL ")
                                  << report.at("layout").get<std::string>() << '\n';
                        for (const auto &issue : report.at("issues"))
                            std::cout << "  " << issue.dump() << '\n';
                        for (const auto &issue : report.at("allowed_overlaps"))
                            std::cout << "  ALLOWED " << issue.dump() << '\n';
                    }
                }
            }
            return status;
        } else if (command == "preview") {
            std::string game;
            bool json = false;
            fs::path layout, sample;
            while (i < args.size()) {
                auto arg = next();
                if (arg == "--json" && !json)
                    json = true;
                else if (arg == "--layout" && layout.empty())
                    layout = fs::absolute(next());
                else if (arg == "--sample-data" && sample.empty())
                    sample = fs::absolute(next());
                else if (game.empty() && !arg.empty() && arg[0] != '-')
                    game = arg;
                else
                    throw std::runtime_error("Unexpected preview argument: " + arg);
            }
            if (!json || game.empty())
                throw std::runtime_error(
                    "Use preview GAME [--layout FILE] [--sample-data FILE] --json.");
            if (layout.empty())
                layout = companion::resolve_layout(workspace / "profile", game);
            auto result = companion::preview::build(workspace, layout, sample);
            if (result.at("profile") != game)
                throw std::runtime_error("Layout profile does not match " + game + ".");
            std::cout << result.dump(2) << '\n';
        } else if (command == "new-game") {
            auto game = next();
            std::string system, title, initials;
            while (i < args.size()) {
                auto option = next();
                if (option == "--system")
                    system = next();
                else if (option == "--title")
                    title = next();
                else if (option == "--initials")
                    initials = next();
                else
                    throw std::runtime_error("Unknown new-game option: " + option);
            }
            if (title.empty()) {
                title = game;
                std::replace(title.begin(), title.end(), '-', ' ');
                bool word = true;
                for (auto &ch : title) {
                    if (word && ch >= 'a' && ch <= 'z')
                        ch = static_cast<char>(ch - 'a' + 'A');
                    word = ch == ' ';
                }
            }
            if (initials.empty()) {
                std::cout << "Game initials (2 or 3 letters, unique): " << std::flush;
                std::getline(std::cin, initials);
            }
            cli::scaffold(workspace, game, system, title, initials);
            std::cout << "Created " << system << "-" << game
                      << ". Simulated design only; live game support was not created.\n";
        } else if (command == "workshop") {
            companion::WorkshopOptions options;
            options.profile = next();
            options.assets = workspace / "profile";
            options.sample_data = companion::workspace_sample_data_directory(workspace);
            while (i < args.size()) {
                auto option = next();
                if (option == "--scale")
                    options.scale = number(next(), 1, 6);
                else if (option == "--seconds")
                    options.seconds = number(next(), 0, 86400);
                else if (option == "--layout")
                    options.layout = fs::absolute(next());
                else if (option == "--sample-data")
                    options.sample_file = fs::absolute(next());
                else if (option == "--headless")
                    options.headless = true;
                else
                    throw std::runtime_error("Unknown workshop option: " + option);
            }
            std::signal(SIGINT, stop);
            std::signal(SIGTERM, stop);
            return companion::run_workshop(options, [] { return interrupted != 0; });
        } else
            throw std::runtime_error("Unknown command: " + command);
        if (i != args.size())
            throw std::runtime_error("Unexpected argument: " + args[i]);
        return 0;
    } catch (const std::exception &error) {
        std::vector<std::string> arguments(argv + 1, argv + argc);
        bool events =
            std::find(arguments.begin(), arguments.end(), "--events-json") != arguments.end();
        bool capture =
            std::find(arguments.begin(), arguments.end(), "capture") != arguments.end() &&
            std::find(arguments.begin(), arguments.end(), "--json") != arguments.end();
        if (events || capture)
            std::cerr << Json{{"version", 1},
                              {"event", "error"},
                              {"code", "command.failed"},
                              {"detail", error.what()}}
                             .dump()
                      << '\n';
        else
            std::cerr << "retro-canvas-cli: " << error.what() << '\n';
        return 1;
    }
}
