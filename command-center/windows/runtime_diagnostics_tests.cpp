#include "runtime_diagnostics.hpp"
#include <chrono>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <iostream>
namespace fs = std::filesystem;

static void check(bool ok) {
    if (!ok)
        throw std::runtime_error("runtime diagnostics check failed");
}

int main(int argc, char **argv) {
    auto root = fs::temp_directory_path() /
                ("retro-canvas-diagnostics-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        check(argc == 2);
        std::ifstream catalogFile(argv[1]);
        const auto catalog = nlohmann::json::parse(catalogFile);
        auto localized = [&](const std::vector<RuntimeIssue> &issues) {
            for (const auto &issue : issues) {
                check(catalog.contains(issue.messageKey) &&
                      catalog.at(issue.messageKey).is_string());
                const auto message = catalog.at(issue.messageKey).get<std::string>();
                for (const auto &[key, value] : issue.parameters)
                    check(!value.empty() && message.find("{" + key + "}") != std::string::npos);
            }
        };
        fs::create_directories(root / L"cores");
        RuntimePaths p{root / L"cli.exe", root / L"panel.exe",    root / L"retroarch.exe",
                       root / L"cores",   root / L"profile.json", root / L"sessions"};
        std::ofstream(p.cli).put('x');
        std::ofstream(p.panel).put('x');
        std::ofstream(p.retroarch).put('x');
        std::ofstream(p.profile) << R"({"id":"gba-example"})";
        auto issues = checkGameRuntime(p);
        check(issues.size() == 1 && issues[0].settingsAction);
        check(issues[0].messageKey == "runtime.windows.core_missing");
        check(issues[0].parameters.at("core") == "mgba_libretro.dll");
        localized(issues);
        std::ofstream(p.cores / L"mgba_libretro.dll").put('x');
        check(checkGameRuntime(p).empty());
        fs::remove(p.panel);
        issues = checkGameRuntime(p);
        check(issues.size() == 1 && !issues[0].settingsAction);
        check(issues[0].messageKey == "runtime.windows.panel_missing");
        localized(issues);
        std::ofstream(p.panel).put('x');
        std::ofstream(p.profile) << R"({"id":"unknown-example"})";
        issues = checkGameRuntime(p);
        check(issues.size() == 1 && !issues[0].settingsAction);
        check(issues[0].messageKey == "runtime.windows.profile_invalid");
        localized(issues);
        std::ofstream(p.sessions).put('x');
        issues = checkGameRuntime(p);
        check(issues.size() == 2 && issues.back().settingsAction);
        check(issues.back().messageKey == "runtime.windows.sessions_invalid");
        localized(issues);
        fs::remove(p.cli);
        fs::remove(p.retroarch);
        fs::remove_all(p.cores);
        issues = checkGameRuntime(p);
        check(issues.size() == 4);
        localized(issues);
        check(issues[0].messageKey == "runtime.windows.tools_missing");
        check(issues[1].messageKey == "runtime.windows.retroarch_missing" &&
              issues[1].settingsAction);
        check(issues[2].messageKey == "runtime.windows.cores_missing" && issues[2].settingsAction);
        fs::remove_all(root);
        return 0;
    } catch (const std::exception &e) {
        fs::remove_all(root);
        std::cerr << e.what() << '\n';
        return 1;
    }
}
