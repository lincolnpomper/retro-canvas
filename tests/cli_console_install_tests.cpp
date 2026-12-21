#include "console_install.hpp"
#include "sha256.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

namespace {
void write(const fs::path &path, const std::string &value) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << value;
    if (!out)
        throw std::runtime_error("fixture write failed");
}

std::string read(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

Json manifest(const fs::path &payload) {
    Json files = Json::object();
    for (const auto &entry : fs::recursive_directory_iterator(payload))
        if (entry.is_regular_file())
            files[entry.path().lexically_relative(payload).generic_string()] =
                cli::sha256_file(entry.path());
    return files;
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-console-install-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto payload = root / "payload", storage = root / "storage", ports = storage / "roms/ports",
             package = payload / "profile/gba/demo";
        fs::create_directories(ports);
        std::string elf(20, '\0');
        elf[0] = 0x7f;
        elf[1] = 'E';
        elf[2] = 'L';
        elf[3] = 'F';
        elf[4] = 2;
        elf[5] = 1;
        elf[18] = static_cast<char>(183);
        write(payload / "bin/retro-canvas", elf);
        write(payload / "bin/retro-canvas-console-launcher", elf);
        write(payload / "profile/index.json",
              Json{{"version", 1},
                   {"default", "gba/demo/layout.json"},
                   {"profiles", {{"gba-demo", "gba/demo/layout.json"}}}}
                  .dump());
        write(package / "layout.json", "{}");
        write(package / "demo.lua", "-- test");
        write(package / "icon.png", "fixture");
        write(package / "profile.json", Json{{"id", "gba-demo"},
                                             {"title", "Demo"},
                                             {"sha1", "a9993e364706816aba3e25717850c26c9cd0d89d"},
                                             {"interpreter", "demo.lua"}}
                                            .dump());
        write(package / "components.json",
              Json{{"components", {{"icon", {{"file", "icon.png"}}}}}}.dump());
        write(payload / "profile/shared/font.png", "font");
        auto rom = root / "game.gba", save = root / "save.srm", core = root / "mgba_libretro.so";
        write(rom, "abc");
        write(save, "original save");
        write(core, "core");
        Json request = {{"game", "gba-demo"},        {"version", std::string(32, 'a')},
                        {"title", "Demo"},           {"rom", rom.string()},
                        {"core", core.string()},     {"save", save.string()},
                        {"files", manifest(payload)}};
        auto base = storage / "retro-canvas-native/gba-demo", old = base / "versions/old",
             current = base / "current", port = ports / "Retro Canvas - Demo.sh";
        fs::create_directories(old);
        fs::create_symlink(old, current);
        write(port, "#!/bin/sh\n# retro-canvas managed test Port\nold\n");
        auto old_port = read(port);
        int validations = 0;
        auto validator = [&](const fs::path &binary, const fs::path &layout) {
            if (!fs::is_regular_file(binary) || !fs::is_regular_file(layout))
                throw std::runtime_error("validation inputs missing");
            ++validations;
        };
        auto fail = [&](const Json &value,
                        const std::function<void(const std::string &)> &point = {}) {
            bool failed = false;
            try {
                cli::install_console_transaction(payload, value, storage, validator, point);
            } catch (const std::exception &) {
                failed = true;
            }
            if (!failed)
                throw std::runtime_error("invalid deployment accepted");
        };
        auto bad = request;
        bad["files"]["bin/retro-canvas"] = std::string(64, '0');
        fail(bad);
        write(rom, "wrong");
        fail(request);
        write(rom, "abc");
        auto marker = root / "outside.txt";
        write(marker, "untouched");
        fs::create_symlink(marker, payload / "profile/gba/demo/escape.png");
        fail(request);
        fs::remove(payload / "profile/gba/demo/escape.png");
        fail(request, [](const std::string &stage) {
            if (stage == "activated")
                throw std::runtime_error("simulated activation failure");
        });
        if (fs::read_symlink(current) != old || read(port) != old_port ||
            read(save) != "original save" || fs::exists(base / "versions" / std::string(32, 'a')))
            throw std::runtime_error("rollback did not restore previous state");
        cli::install_console_transaction(payload, request, storage, validator);
        auto installed = base / "versions" / std::string(32, 'a');
        if (fs::read_symlink(current) != installed ||
            read(port).find("retro-canvas managed test Port") == std::string::npos ||
            read(save) != "original save" || validations < 2)
            throw std::runtime_error("deployment activation failed");
        if (!fs::is_regular_file(base / ("port-before-" + std::string(32, 'a') + ".sh")) ||
            !fs::is_directory(old))
            throw std::runtime_error("previous installation was not preserved");
        auto current_before = fs::read_symlink(current);
        auto installed_port = read(port);
        auto retry = request;
        retry["version"] = std::string(32, 'b');
        write(port, "unmanaged user port\n");
        try {
            cli::install_console_transaction(payload, retry, storage, validator);
            throw std::runtime_error("unmanaged Port was accepted");
        } catch (const std::exception &e) {
            const std::string message = e.what();
            if (message.find("unmanaged Port") == std::string::npos ||
                message.find(port.string()) == std::string::npos ||
                message.find("left unchanged") == std::string::npos)
                throw std::runtime_error("unmanaged Port diagnostic lacks context: " + message);
        }
        if (read(port) != "unmanaged user port\n" || fs::read_symlink(current) != current_before ||
            read(save) != "original save")
            throw std::runtime_error("unmanaged Port was changed");
        write(port, installed_port);
        auto temp = ports / (".retro-port-" + std::string(32, 'c'));
        write(temp, "user data");
        retry["version"] = std::string(32, 'c');
        fail(retry);
        if (read(temp) != "user data" || fs::read_symlink(current) != current_before)
            throw std::runtime_error("unowned temporary file was changed");
        auto profile_request = request;
        profile_request["mode"] = "profile";
        profile_request["version"] = std::string(32, 'd');
        write(port, "unmanaged user port\n");
        cli::install_console_transaction(payload, profile_request, storage, validator);
        if (read(port) != "unmanaged user port\n" ||
            fs::read_symlink(current) != base / "versions" / std::string(32, 'd'))
            throw std::runtime_error("profile deployment changed the Port or failed to activate");
        profile_request["version"] = std::string(32, 'e');
        fail(profile_request, [](const std::string &stage) {
            if (stage == "activated")
                throw std::runtime_error("simulated profile activation failure");
        });
        if (fs::read_symlink(current) != base / "versions" / std::string(32, 'd') ||
            read(port) != "unmanaged user port\n")
            throw std::runtime_error("profile rollback did not preserve the previous deployment");
        auto clean_storage = root / "storage-without-ports";
        profile_request["rom"] = "";
        profile_request["core"] = "";
        profile_request["save"] = nullptr;
        cli::install_console_transaction(payload, profile_request, clean_storage, validator);
        if (fs::exists(clean_storage / "roms/ports") ||
            !fs::is_symlink(clean_storage / "retro-canvas-native/gba-demo/current"))
            throw std::runtime_error("profile deployment unexpectedly depends on Ports");
        auto stock_storage = root / "stock-storage";
        cli::install_console_transaction(payload, profile_request, stock_storage, validator, {},
                                         true);
        if (!fs::is_symlink(stock_storage / "profiles/gba-demo/current") ||
            fs::exists(stock_storage / "roms/ports"))
            throw std::runtime_error("stock profile deployment did not use its profile directory");
        try {
            cli::install_console_transaction(payload, request, stock_storage, validator, {}, true);
            throw std::runtime_error("stock OS accepted a Port deployment");
        } catch (const std::runtime_error &error) {
            if (std::string(error.what()) != "Stock OS supports profile deployment only.")
                throw;
        }
        fs::remove_all(root);
        std::cout << "PASS: console transaction checks, SHA-1, rollback, unmanaged Port and save "
                     "protection\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
