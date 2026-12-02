#include "game_preferences.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;
int main() {
    wchar_t temp[MAX_PATH]{}; GetTempPathW(MAX_PATH, temp);
    fs::path root = fs::path(temp) / (L"retro-preferences-test-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    try {
        fs::create_directories(root); auto file = root / L"preferences.json";
        saveGamePreference(file, "gba-first", {root / L"first.gba", std::nullopt, 2});
        saveGamePreference(file, "gba-second", {root / L"second.gba", root / L"save.srm", 3});
        auto values = readGamePreferences(file);
        if (values.size() != 2 || values["gba-first"]["scale"] != 2 || values["gba-second"]["save"].is_null()) throw std::runtime_error("Preferences were not preserved.");
        saveGamePreference(file, "gba-first", {root / L"first.gba", root / L"first.srm", 5});
        values = readGamePreferences(file);
        if (values.size() != 2 || values["gba-first"]["scale"] != 5 || values["gba-first"]["save"].is_null() || values["gba-second"]["scale"] != 3) throw std::runtime_error("Changing a game save or scale changed another game.");
        saveGamePreference(file, "gba-first", {root / L"first.gba", std::nullopt, 5});
        values = readGamePreferences(file);
        if (!values["gba-first"]["save"].is_null() || values["gba-first"]["scale"] != 5 || values["gba-second"]["save"].is_null()) throw std::runtime_error("Clearing a save did not preserve other preferences.");
        { std::ofstream out(file, std::ios::binary); out << "{invalid"; }
        bool rejected = false; try { saveGamePreference(file, "gba-first", {root / L"first.gba", std::nullopt, 2}); } catch (...) { rejected = true; }
        std::ifstream in(file, std::ios::binary); std::string contents((std::istreambuf_iterator<char>(in)), {}); in.close();
        if (!rejected || contents != "{invalid") throw std::runtime_error("Malformed settings were changed.");
        fs::remove_all(root); std::cout << "PASS: game preferences and malformed-file preservation\n"; return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; std::error_code ignored; fs::remove_all(root, ignored); return 1; }
}
