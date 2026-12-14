#include "settings.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using Json = nlohmann::json;
#ifdef _WIN32
constexpr bool windows = true;
#else
constexpr bool windows = false;
#endif
int main() {
    auto root = fs::temp_directory_path() /
                ("retro-settings-test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root);
        auto path = root / "settings.json";
        auto settings = cli::read_settings(path, root, windows);
        if (settings.at("console_host") != "" || !settings.at("consoles").empty())
            throw std::runtime_error("fresh settings should not create a console");
        const auto windows_defaults = cli::settings_defaults(root, true);
        if (windows_defaults.at("console_host") != "" || !windows_defaults.at("consoles").empty())
            throw std::runtime_error("Windows defaults unexpectedly contain a console");
        const Json saved = {{"console_host", "saved.local"},
                            {"consoles", Json::array({Json{{"name", "Saved"},
                                                           {"host", "saved.local"},
                                                           {"model", "rg-ds-plus"}}})}};
        const auto existing = cli::effective_settings(cli::settings_defaults(root, windows), saved);
        if (existing.at("console_host") != "saved.local" ||
            existing.at("consoles") != saved.at("consoles"))
            throw std::runtime_error("saved console settings were not preserved");
        if (fs::u8path(settings.at("workspace").get<std::string>()) !=
            root / "Documents" / "Retro-Canvas")
            throw std::runtime_error("incorrect workspace default");
        auto screenshots = (root / "screen captures").u8string();
        {
            std::ofstream out(path);
            out << Json{{"screenshots", screenshots},
                        {"console_host", "user@console.local"},
                        {"ignored", 123}};
        }
        settings = cli::read_settings(path, root, windows);
        if (settings.at("screenshots") != screenshots ||
            settings.at("console_host") != "user@console.local" || settings.contains("ignored"))
            throw std::runtime_error("settings override failed");
        settings["consoles"].push_back(
            {{"name", "Original RG DS"}, {"host", "rgds.local"}, {"model", "rg-ds"}});
        settings["console_host"] = "updated.local";
        const auto merged = cli::merged_settings(path, settings);
        if (merged.at("console_host") != "updated.local" || merged.at("ignored") != 123 ||
            cli::read_settings_file(path).at("console_host") != "user@console.local" ||
            merged.at("consoles").size() != 1)
            throw std::runtime_error("merge lost settings or wrote to disk");
        for (const auto &bad : std::vector<Json>{
                 Json{{"workspace", "relative"}}, Json{{"console_host", "-bad"}},
                 Json{{"screenshots", 3}}, Json{{"workspace", "\n"}},
                 Json{{"consoles",
                       Json::array({Json{{"name", "Empty"}, {"host", ""}, {"model", "rg-ds"}}})}},
                 Json{{"consoles",
                       Json::array(
                           {Json{{"name", "Invalid"}, {"host", "device"}, {"model", "unknown"}}})}},
                 Json{{"consoles",
                       Json::array(
                           {Json{{"name", "One"}, {"host", "same"}, {"model", "rg-ds"}},
                            Json{{"name", "Two"}, {"host", "same"}, {"model", "rg-ds-plus"}}})}},
                 Json::array()}) {
            {
                std::ofstream out(path);
                out << bad;
            }
            bool rejected = false;
            try {
                cli::read_settings(path, root, windows);
            } catch (const std::exception &) {
                rejected = true;
            }
            if (!rejected)
                throw std::runtime_error("invalid settings accepted");
            rejected = false;
            try {
                cli::merged_settings(path, settings);
            } catch (const std::exception &) {
                rejected = true;
            }
            if (!rejected)
                throw std::runtime_error("invalid existing settings accepted for merge");
        }
        {
            std::ofstream out(path);
            out << "{broken";
        }
        bool rejected = false;
        try {
            cli::read_settings(path, root, windows);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("malformed settings accepted");
        fs::remove_all(root);
        std::cout << "PASS: native settings defaults, overrides and validation\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
