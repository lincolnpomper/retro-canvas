#include "console_install.hpp"
#include "console_device.hpp"
#include "process.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#if defined(__linux__)
#include <cstdio>
#include <cstdlib>
#include <sys/wait.h>
#endif
namespace fs = std::filesystem;

#if defined(__linux__)
// Logging must never change the result of a deployment.
static void log_deployment(const companion::Json &request, const std::string &result,
                           const std::string &error = {}, bool stock = false) noexcept {
    try {
        const fs::path directory =
            stock ? "/userdata/retro-canvas-stock" : "/storage/retro-canvas-native";
        fs::create_directories(directory);
        companion::Json entry = {
            {"timestamp_unix", std::chrono::duration_cast<std::chrono::seconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count()},
            {"result", result},
            {"error", error}};
        for (const auto *key : {"game", "title", "device", "rom", "save", "version"})
            if (request.contains(key) && (request[key].is_string() || request[key].is_null()))
                entry[key] = request[key];
        std::ofstream output(directory / "deploy.log", std::ios::app);
        output << entry.dump() << '\n';
    } catch (...) {
    }
}
#endif

int main(int argc, char **argv) {
#if defined(__linux__)
    companion::Json request = companion::Json::object();
    bool stock = false;
#endif
    try {
#if !defined(__linux__)
        (void)argc;
        (void)argv;
        throw std::runtime_error("The console installer runs on Linux only.");
#else
        if (argc != 2 && !(argc == 3 && std::string(argv[2]) == "--stock"))
            throw std::runtime_error(
                "Usage: retro-canvas-console-installer STAGING_DIRECTORY [--stock]");
        stock = argc == 3;
        const fs::path staging = fs::absolute(argv[1]);
        if (fs::is_symlink(fs::symlink_status(staging)) || !fs::is_directory(staging) ||
            fs::is_symlink(fs::symlink_status(staging / "request.json")))
            throw std::runtime_error("Invalid staging directory.");
        std::ifstream input(staging / "request.json");
        if (!input)
            throw std::runtime_error("Cannot read deployment request.");
        request = companion::Json::parse(input);
        if (stock) {
            if (!fs::is_regular_file("/mnt/vendor/bin/dmenu.bin"))
                throw std::runtime_error("Anbernic stock OS was not detected.");
            const auto device = request.value("device", std::string("rg-ds-plus"));
            const auto expected = device == "rg-ds-plus" ? "1024x768"
                                  : device == "rg-ds"    ? "640x480"
                                                         : "";
            if (std::string(expected).empty())
                throw std::runtime_error("Unsupported console model.");
            for (const auto *name : {"DSI-1", "DSI-2"}) {
                const auto dir = fs::path("/sys/class/drm") / (std::string("card0-") + name);
                std::ifstream modes(dir / "modes"), status(dir / "status");
                std::string mode, connection;
                bool found = false;
                while (std::getline(modes, mode))
                    if (mode == expected)
                        found = true;
                std::getline(status, connection);
                if (!found || connection != "connected")
                    throw std::runtime_error(
                        "Stock console displays do not match the selected model.");
            }
        } else {
            // Check the selected device before changing its installed Port.
            const fs::path runtime = "/run/0-runtime-dir";
            setenv("XDG_RUNTIME_DIR", runtime.c_str(), 1);
            setenv("WAYLAND_DISPLAY", "wayland-1", 1);
            for (const auto &entry : fs::directory_iterator(runtime)) {
                if (entry.path().filename().string().rfind("sway-ipc", 0) == 0 &&
                    fs::is_socket(entry.symlink_status())) {
                    setenv("SWAYSOCK", entry.path().c_str(), 1);
                    break;
                }
            }
            FILE *process = popen("swaymsg -t get_outputs", "r");
            if (!process)
                throw std::runtime_error("Cannot inspect console displays.");
            std::string output;
            char buffer[4096];
            bool oversized = false;
            while (fgets(buffer, sizeof(buffer), process)) {
                if (!oversized) {
                    output += buffer;
                    oversized = output.size() > 1024 * 1024;
                }
            }
            int status = pclose(process);
            if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0 || oversized)
                throw std::runtime_error("Cannot inspect console displays.");
            cli::validate_console_displays(companion::Json::parse(output),
                                           request.value("device", std::string("rg-ds-plus")));
        }
        cli::install_console_transaction(
            staging / "payload", request, stock ? "/userdata/retro-canvas-stock" : "/storage",
            [](const fs::path &binary, const fs::path &layout) {
                if (cli::run_process({binary.string(), "--validate-layout", layout.string()}) != 0)
                    throw std::runtime_error("The installed renderer rejected the layout.");
            },
            {}, stock);
        std::cout << (request.value("mode", std::string("port")) == "profile"
                          ? "Console profile installed for "
                          : "Console Port installed for ")
                  << request.at("title").get<std::string>() << ".\n";
        log_deployment(request, "success", {}, stock);
        return 0;
#endif
    } catch (const std::exception &e) {
#if defined(__linux__)
        log_deployment(request, "failure", e.what(), stock);
#endif
        std::cerr << "Console installation failed: " << e.what() << '\n';
        return 1;
    }
}
