#include "game_preferences.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

int main() {
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    fs::path root =
        fs::path(temp) / (L"retro-preferences-test-" + std::to_wstring(GetCurrentProcessId()) +
                          L"-" + std::to_wstring(GetTickCount64()));
    try {
        fs::create_directories(root);
        auto file = root / L"preferences.json";
        if (readGamePreference(file, "gba-first"))
            throw std::runtime_error("Missing preference was returned.");
        saveGameRomPreference(file, "gba-first", root / L"first.gba");
        auto initial = readGamePreference(file, "gba-first");
        if (!initial || initial->rom != root / L"first.gba" || initial->save || initial->scale != 2)
            throw std::runtime_error("Default ROM preference differs.");
        saveGamePreference(file, "gba-first", {root / L"first.gba", std::nullopt, 2});
        saveGamePreference(file, "gba-second", {root / L"second.gba", root / L"save.srm", 3});
        auto values = readGamePreferences(file);
        if (values.size() != 2 || values["gba-first"]["scale"] != 2 ||
            values["gba-second"]["save"].is_null())
            throw std::runtime_error("Preferences were not preserved.");
        saveGameSavePreference(file, "gba-first", *initial, root / L"first.srm");
        if (!saveGameScalePreference(file, "gba-first", 5) ||
            saveGameScalePreference(file, "gba-first", 5) ||
            saveGameScalePreference(file, "missing", 3))
            throw std::runtime_error("Scale update differs.");
        values = readGamePreferences(file);
        if (values.size() != 2 || values["gba-first"]["scale"] != 5 ||
            values["gba-first"]["save"].is_null() || values["gba-second"]["scale"] != 3)
            throw std::runtime_error("Changing a game save or scale changed another game.");
        saveGameRomPreference(file, "gba-first", root / L"replacement.gba");
        auto replaced = readGamePreference(file, "gba-first");
        auto second = readGamePreference(file, "gba-second");
        if (!replaced || replaced->rom != root / L"replacement.gba" ||
            replaced->save != root / L"first.srm" || replaced->scale != 5 || !second ||
            second->scale != 3)
            throw std::runtime_error("Replacing ROM changed other preferences.");
        saveGameSavePreference(file, "gba-first", *replaced, std::nullopt);
        values = readGamePreferences(file);
        if (!values["gba-first"]["save"].is_null() || values["gba-first"]["scale"] != 5 ||
            values["gba-second"]["save"].is_null())
            throw std::runtime_error("Clearing a save did not preserve other preferences.");
        {
            std::ofstream out(file, std::ios::binary);
            out << "{invalid";
        }
        bool rejected = false;
        try {
            saveGamePreference(file, "gba-first", {root / L"first.gba", std::nullopt, 2});
        } catch (...) {
            rejected = true;
        }
        bool romRejected = false;
        try {
            saveGameRomPreference(file, "gba-first", root / L"first.gba");
        } catch (const std::exception &) {
            romRejected = true;
        }
        std::ifstream in(file, std::ios::binary);
        std::string contents((std::istreambuf_iterator<char>(in)), {});
        in.close();
        if (!rejected || !romRejected || contents != "{invalid")
            throw std::runtime_error("Malformed settings were changed.");
        fs::remove_all(root);
        std::cout << "PASS: game preferences and malformed-file preservation\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        std::error_code ignored;
        fs::remove_all(root, ignored);
        return 1;
    }
}
