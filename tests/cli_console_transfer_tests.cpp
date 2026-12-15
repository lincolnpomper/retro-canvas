#include "console_prepare.hpp"
#include "console_transfer.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace fs = std::filesystem;
using companion::Json;

void write(const fs::path &p, const std::string &s) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f << s;
    if (!f)
        throw std::runtime_error("fixture write failed");
}

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-transfer-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto ws = root / "workspace", game = ws / "profile/gba/demo", bin = root / "binary",
             out = root / "prepared";
        std::string elf(20, '\0');
        elf[0] = 0x7f;
        elf[1] = 'E';
        elf[2] = 'L';
        elf[3] = 'F';
        elf[4] = 2;
        elf[5] = 1;
        elf[18] = static_cast<char>(183);
        write(bin, elf);
        write(ws / "profile/index.json", Json{{"version", 1},
                                              {"default", "gba/demo/layout.json"},
                                              {"profiles", {{"gba-demo", "gba/demo/layout.json"}}}}
                                             .dump());
        write(game / "layout.json", "{}");
        write(game / "demo.lua", "-- test");
        write(game / "images/icon.png", "png");
        write(ws / "profile/shared/font.png", "font");
        write(game / "profile.json", Json{{"id", "gba-demo"},
                                          {"title", "Demo"},
                                          {"sha1", std::string(40, 'a')},
                                          {"interpreter", "demo.lua"}}
                                         .dump());
        write(game / "components.json",
              Json{{"components", {{"icon", {{"file", "images/icon.png"}}}}}}.dump());
        cli::prepare_console(ws, "gba-demo", bin, bin, out, std::string(32, 'a'), "/roms/demo.gba",
                             "/usr/lib/libretro/mgba_libretro.so");
        auto stock_out = root / "stock-prepared";
        cli::prepare_console(ws, "gba-demo", bin, bin, stock_out, std::string(32, 'b'), "", "", "",
                             "rg-ds-plus", true);
        std::vector<std::vector<std::string>> stock_calls;
        cli::transfer_console(
            stock_out, bin, "anbernic.local",
            [&](const auto &args) {
                stock_calls.push_back(args);
                return 0;
            },
            true);
        if (stock_calls.size() != 7 ||
            stock_calls[1].back().find("/userdata/.retro-canvas-deploy-") == std::string::npos ||
            stock_calls[5].back().find(" --stock") == std::string::npos)
            throw std::runtime_error("stock profile transfer did not use the stock installer");
        for (int fail = -1; fail < 7; ++fail) {
            std::vector<std::vector<std::string>> calls;
            bool error = false;
            try {
                cli::transfer_console(out, bin, "rgdsplus.local", [&](const auto &args) {
                    calls.push_back(args);
                    return static_cast<int>(calls.size()) - 1 == fail ? 1 : 0;
                });
            } catch (const std::exception &) {
                error = true;
            }
            if (error != (fail >= 0))
                throw std::runtime_error("incorrect transfer result");
            bool cleanup =
                !calls.empty() &&
                calls.back().back().find("rm -rf -- /storage/.cache/retro-canvas-deploy-") == 0;
            if (cleanup != (fail < 0 || fail >= 2))
                throw std::runtime_error("unsafe or missing cleanup");
        }
        int calls = 0;
        bool error = false;
        try {
            cli::transfer_console(out, bin, "bad;host", [&](const auto &) {
                ++calls;
                return 0;
            });
        } catch (const std::exception &) {
            error = true;
        }
        if (!error || calls)
            throw std::runtime_error("unsafe host accepted");
        write(out / "payload/profile/gba/demo/layout.json", "modified");
        error = false;
        try {
            cli::transfer_console(out, bin, "rgdsplus.local", [&](const auto &) {
                ++calls;
                return 0;
            });
        } catch (const std::exception &) {
            error = true;
        }
        if (!error || calls)
            throw std::runtime_error("modified payload accepted");
        auto script = root / "integration.sh";
        write(script, "#!/bin/sh\n");
        auto stock_launcher = root / "stock-launcher.sh", stock_manager = root / "stock-manager.sh";
        write(stock_launcher, "#!/bin/sh\n");
        write(stock_manager, "#!/bin/sh\n");
        stock_calls.clear();
        cli::transfer_console_integration(
            "anbernic.local", "enable", bin, script, std::string(32, 'c'),
            [&](const auto &args) {
                stock_calls.push_back(args);
                return 0;
            },
            true, stock_launcher, stock_manager);
        if (stock_calls.size() != 6 ||
            stock_calls[4].back().find("manage-integration.sh --install") == std::string::npos ||
            stock_calls[5].back().find("/userdata/.retro-canvas-integration-") == std::string::npos)
            throw std::runtime_error("stock integration did not transfer and install its payload");
        stock_calls.clear();
        cli::transfer_console_integration(
            "anbernic.local", "disable", bin, script, "",
            [&](const auto &args) {
                stock_calls.push_back(args);
                return 0;
            },
            true);
        if (stock_calls.size() != 1 ||
            stock_calls[0].back().find(
                "/userdata/retro-canvas-stock/manage-integration.sh --disable") ==
                std::string::npos)
            throw std::runtime_error("stock integration did not invoke its disable operation");
        for (int fail = -1; fail < 5; ++fail) {
            std::vector<std::vector<std::string>> commands;
            bool failed = false;
            try {
                cli::transfer_console_integration(
                    "rgdsplus.local", "enable", bin, script, std::string(32, 'a'),
                    [&](const auto &args) {
                        commands.push_back(args);
                        return static_cast<int>(commands.size()) - 1 == fail ? 1 : 0;
                    });
            } catch (const std::exception &) {
                failed = true;
            }
            if (failed != (fail >= 0))
                throw std::runtime_error("incorrect integration transfer result");
            const bool cleaned = commands.back().back().find(
                                     "rm -rf -- /storage/.cache/retro-canvas-integration-") == 0;
            if (cleaned != (fail < 0 || fail >= 1))
                throw std::runtime_error("integration staging cleanup missing");
        }
        calls = 0;
        cli::transfer_console_integration(
            "rgdsplus.local", "disable", {}, {}, "", [&](const auto &args) {
                ++calls;
                if (args.back().find("--disable-rocknix") == std::string::npos)
                    throw std::runtime_error("incorrect integration disable action");
                return 0;
            });
        if (calls != 1)
            throw std::runtime_error("incorrect integration disable transfer");
        for (int result : {0, 1, 2, 3, 4, 255}) {
            bool failed = false;
            try {
                auto status =
                    cli::console_integration_status("rgdsplus.local", [&](const auto &args) {
                        if (args.front() != "ssh" || args[7] != "rgdsplus.local" ||
                            args.back().find("Retro Canvas managed launcher v1") ==
                                std::string::npos)
                            throw std::runtime_error("incorrect integration status command");
                        return result;
                    });
                if ((result == 0 && status != cli::ConsoleIntegrationStatus::enabled) ||
                    (result == 1 && status != cli::ConsoleIntegrationStatus::disabled) ||
                    (result == 3 && status != cli::ConsoleIntegrationStatus::stock_disabled) ||
                    (result == 4 && status != cli::ConsoleIntegrationStatus::stock_enabled))
                    throw std::runtime_error("incorrect integration status");
            } catch (const std::exception &) {
                failed = true;
            }
            if (failed != (result == 2 || result == 255))
                throw std::runtime_error("incorrect integration status failure");
        }
        calls = 0;
        try {
            cli::console_integration_status("-unsafe", [&](const auto &) {
                ++calls;
                return 0;
            });
            throw std::runtime_error("unsafe integration status host accepted");
        } catch (const std::runtime_error &e) {
            if (std::string(e.what()) != "Invalid SSH host." || calls)
                throw;
        }
        fs::remove_all(root);
        std::cout << "PASS: simulated SSH transfer, failure cleanup, host and payload checks\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
