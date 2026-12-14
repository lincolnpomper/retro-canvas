#include "app_settings.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

int main() {
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    auto root =
        fs::path(temp) / (L"retro-app-settings-test-" + std::to_wstring(GetCurrentProcessId()) +
                          L"-" + std::to_wstring(GetTickCount64()));
    try {
        fs::create_directories(root);
        auto file = root / L"settings.json";
        // A detected installation is only a suggestion; existing settings always win.
        auto retroarch = root / L"AppData/Local/Programs/RetroArch";
        auto incomplete = root / L"AppData/Roaming/RetroArch";
        fs::create_directories(incomplete);
        {
            std::ofstream executable(incomplete / L"retroarch.exe");
            executable << "fixture";
        }
        fs::create_directories(retroarch / L"cores");
        {
            std::ofstream executable(retroarch / L"retroarch.exe");
            executable << "fixture";
        }
        auto values = readAppSettings(file, root);
        if (!values.at("consoles").empty() || values.at("console_host") != "")
            throw std::runtime_error("Fresh settings unexpectedly contain a console.");
        writeAppSettings(file, values);
        if (fs::u8path(values.at("retroarch").get<std::string>()) != retroarch / L"retroarch.exe" ||
            fs::u8path(values.at("retroarch_cores").get<std::string>()) != retroarch / L"cores")
            throw std::runtime_error(
                "RetroArch discovery did not return the installation and its cores.");
        auto custom = values;
        custom["retroarch"] = (root / L"custom/retroarch.exe").string();
        custom["retroarch_cores"] = (root / L"custom/cores").string();
        writeAppSettings(file, custom);
        if (readAppSettings(file, root) != custom)
            throw std::runtime_error("Discovery replaced configured RetroArch paths.");
        {
            std::ofstream partial(file);
            partial << nlohmann::json{{"retroarch", custom.at("retroarch")}}.dump();
        }
        auto partial = readAppSettings(file, root);
        if (partial.at("retroarch") != custom.at("retroarch") ||
            fs::u8path(partial.at("retroarch_cores").get<std::string>()) !=
                root / L"AppData/Roaming/RetroArch/cores")
            throw std::runtime_error("Discovery changed partially configured paths.");
        // Restore the fixture for the existing settings checks.
        fs::remove(file);
        writeAppSettings(file, values);
        if (readAppSettings(file, root) != values)
            throw std::runtime_error("Settings round-trip failed.");
        {
            auto existing = values;
            existing["future_key"] = {{"nested", true}};
            std::ofstream out(file);
            out << existing.dump();
        }
        auto updated = values;
        updated["console_host"] = "newhost.local";
        writeAppSettings(file, updated);
        {
            std::ifstream in(file);
            auto preserved = nlohmann::json::parse(in);
            if (preserved.at("future_key").at("nested") != true ||
                preserved.at("console_host") != "newhost.local")
                throw std::runtime_error("Other settings were not preserved.");
        }
        values = updated;
        auto invalid = values;
        invalid["workspace"] = "relative";
        bool rejected = false;
        try {
            writeAppSettings(file, invalid);
        } catch (...) {
            rejected = true;
        }
        if (!rejected || readAppSettings(file, root) != values)
            throw std::runtime_error("Invalid path was saved.");
        {
            std::ofstream out(file);
            out << "{\"workspace\":\"relative\"}";
        }
        rejected = false;
        try {
            writeAppSettings(file, values);
        } catch (...) {
            rejected = true;
        }
        {
            std::ifstream in(file);
            std::string text((std::istreambuf_iterator<char>(in)), {});
            if (!rejected || text != "{\"workspace\":\"relative\"}")
                throw std::runtime_error("Invalid existing settings were replaced.");
        }
        {
            std::ofstream out(file);
            out << "{broken";
        }
        rejected = false;
        try {
            writeAppSettings(file, values);
        } catch (...) {
            rejected = true;
        }
        std::ifstream in(file);
        std::string text((std::istreambuf_iterator<char>(in)), {});
        in.close();
        if (!rejected || text != "{broken")
            throw std::runtime_error("Malformed settings were replaced.");
        fs::remove_all(root);
        std::cout << "PASS: settings validation and preservation\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        std::error_code ignored;
        fs::remove_all(root, ignored);
        return 1;
    }
}
