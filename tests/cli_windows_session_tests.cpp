#include "session_windows.hpp"
#include <nlohmann/json.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;
using nlohmann::json;
int main() {
    auto root = fs::temp_directory_path() / ("retro-windows-session-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto folder = root / "profile/gba/fire-emblem-sacred-stones"; fs::create_directories(folder);
        std::ofstream(folder / "layout.json") << "{}"; std::ofstream(folder / "script.lua") << "return {}";
        std::ofstream(folder / "profile.json") << json{{"id","gba-fire-emblem-sacred-stones"},{"title","Test"},{"sha1","a9993e364706816aba3e25717850c26c9cd0d89d"},{"interpreter","script.lua"},{"windows_retroarch_session",{{"core","mgba_libretro.dll"},{"rom_extension",".gba"},{"rom_address",134217728},{"core_ids",json::array({"mGBA"})}}}};
        std::ofstream(root / "profile/index.json") << json{{"version",1},{"default","gba/fire-emblem-sacred-stones/layout.json"},{"profiles",{{"gba-fire-emblem-sacred-stones","gba/fire-emblem-sacred-stones/layout.json"}}}};
        auto rom = root / "test.gba"; { std::ofstream out(rom, std::ios::binary); out << "wrong"; }
        cli::WindowsSessionOptions options; options.rom = rom; options.expected = "gba-fire-emblem-sacred-stones"; options.experimental = true; options.seconds = 1;
        options.retroarch = root / "missing.exe"; options.cores = root / "cores"; options.sessions = root / "sessions";
        bool rejected = false; try { cli::run_windows_session(root, root, options); } catch (...) { rejected = true; }
        if (!rejected || fs::exists(options.sessions)) throw std::runtime_error("A wrong ROM created a session.");
        { std::ofstream out(rom, std::ios::binary); out << "abc"; }
        rejected = false; try { cli::run_windows_session(root, root, options); } catch (...) { rejected = true; }
        if (!rejected || fs::exists(options.sessions)) throw std::runtime_error("Missing tools created a session.");
        fs::create_directories(options.cores);
        std::ofstream(options.cores / "mgba_libretro.dll") << "test";
        std::ofstream(root / "retro-canvas.exe") << "test";
        std::ofstream(options.retroarch) << "legacy RetroArch";
        auto profilePath = folder / "profile.json";
        json profile;
        { std::ifstream in(profilePath); in >> profile; }
        profile["windows_retroarch_session"]["core"] = "../outside.dll";
        std::ofstream(profilePath) << profile;
        rejected = false;
        try { cli::run_windows_session(root, root, options); }
        catch (const std::exception& e) { rejected = std::string(e.what()).find("Invalid Windows session profile") != std::string::npos; }
        if (!rejected || fs::exists(options.sessions)) throw std::runtime_error("Core path traversal was not rejected.");
        profile["windows_retroarch_session"]["core"] = "mgba_libretro.dll";
        std::ofstream(profilePath) << profile;
        rejected = false;
        try { cli::run_windows_session(root, root, options); }
        catch (const std::exception& e) { rejected = std::string(e.what()).find("localhost-only") != std::string::npos; }
        if (!rejected || fs::exists(options.sessions)) throw std::runtime_error("Unsupported RetroArch was not rejected before session creation.");
        options.experimental = false; rejected = false; try { cli::run_windows_session(root, root, options); } catch (...) { rejected = true; }
        if (!rejected || fs::exists(options.sessions)) throw std::runtime_error("Nonexperimental launch was accepted.");
        fs::remove_all(root); std::cout << "PASS: Windows session rejects unsafe inputs before creating a session\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; std::error_code ignored; fs::remove_all(root, ignored); return 1; }
}
