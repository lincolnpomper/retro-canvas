#include "runtime_diagnostics.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <iostream>
namespace fs = std::filesystem;
static void check(bool ok) { if (!ok) throw std::runtime_error("runtime diagnostics check failed"); }
int main() {
    auto root = fs::temp_directory_path() / (L"retro-canvas-diagnostics-" + std::to_wstring(GetCurrentProcessId()));
    try {
        fs::create_directories(root / L"cores");
        RuntimePaths p{root/L"cli.exe",root/L"panel.exe",root/L"retroarch.exe",root/L"cores",root/L"profile.json",root/L"sessions"};
        std::ofstream(p.cli).put('x'); std::ofstream(p.panel).put('x'); std::ofstream(p.retroarch).put('x');
        std::ofstream(p.profile) << R"({"windows_retroarch_session":{"core":"mgba_libretro.dll"}})";
        auto issues=checkGameRuntime(p); check(issues.size()==1 && issues[0].settingsAction);
        std::ofstream(p.cores/L"mgba_libretro.dll").put('x'); check(checkGameRuntime(p).empty());
        fs::remove(p.panel); issues=checkGameRuntime(p); check(issues.size()==1 && !issues[0].settingsAction);
        std::ofstream(p.panel).put('x'); std::ofstream(p.profile) << R"({"windows_retroarch_session":{"core":"../bad.dll"}})";
        issues=checkGameRuntime(p); check(issues.size()==1 && !issues[0].settingsAction);
        std::ofstream(p.sessions).put('x'); issues=checkGameRuntime(p); check(issues.size()==2 && issues.back().settingsAction);
        fs::remove_all(root); return 0;
    } catch (const std::exception& e) { fs::remove_all(root); std::cerr << e.what() << '\n'; return 1; }
}
