#include "console_install.hpp"
#include "console_check.hpp"
#include "console_rom.hpp"
#include "layout.hpp"
#include "sha256.hpp"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
Json read(const fs::path &file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Cannot read " + file.string());
    return Json::parse(in);
}

std::string read_text(const fs::path &file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Cannot read " + file.string());
    return std::string(std::istreambuf_iterator<char>(in), {});
}

void write(const fs::path &file, const std::string &value) {
    std::ofstream out(file, std::ios::binary);
    out << value;
    if (!out)
        throw std::runtime_error("Cannot write " + file.string());
}

fs::path safe_relative(const std::string &value) {
    fs::path path = fs::u8path(value);
    if (value.empty() || path.is_absolute() || path.has_root_name())
        throw std::runtime_error("Invalid payload path.");
    for (const auto &part : path)
        if (part == ".." || part == ".")
            throw std::runtime_error("Unsafe payload path.");
    return path;
}

std::string quote(const std::string &value) {
    std::string out = "'";
    for (auto c : value)
        out += c == '\'' ? "'\\''" : std::string(1, c);
    return out + "'";
}

bool present(const fs::path &path) {
    std::error_code ec;
    auto status = fs::symlink_status(path, ec);
    return !ec && status.type() != fs::file_type::not_found;
}

void verify_payload(const fs::path &payload, const Json &files) {
    if (!files.is_object() || files.empty())
        throw std::runtime_error("Missing payload checksums.");
    std::set<std::string> expected;
    for (auto it = files.begin(); it != files.end(); ++it) {
        auto relative = safe_relative(it.key());
        auto name = relative.generic_string();
        if (!expected.insert(name).second || !it.value().is_string() ||
            !std::regex_match(it.value().get<std::string>(), std::regex("[a-f0-9]{64}")))
            throw std::runtime_error("Invalid payload checksum entry.");
        auto file = payload / relative;
        if (fs::is_symlink(fs::symlink_status(file)) || !fs::is_regular_file(file) ||
            fs::file_size(file) > 128U * 1024 * 1024)
            throw std::runtime_error("Missing or unsafe payload file: " + name);
        auto root = fs::canonical(payload), canonical = fs::canonical(file),
             local = canonical.lexically_relative(root);
        if (local.empty() || *local.begin() == ".." ||
            sha256_file(file) != it.value().get<std::string>())
            throw std::runtime_error("Payload checksum mismatch: " + name);
    }
    for (const auto &entry : fs::recursive_directory_iterator(payload)) {
        if (entry.is_symlink())
            throw std::runtime_error("Payload symlinks are not allowed.");
        if (entry.is_directory())
            continue;
        if (!entry.is_regular_file() ||
            !expected.count(entry.path().lexically_relative(payload).generic_string()))
            throw std::runtime_error("Unexpected payload file.");
    }
}
} // namespace

void verify_console_payload(const fs::path &payload, const Json &files) {
    verify_payload(payload, files);
}

void install_console_transaction(
    const fs::path &payload, const Json &request, const fs::path &storage,
    const std::function<void(const fs::path &, const fs::path &)> &validate,
    const std::function<void(const std::string &)> &checkpoint, bool stock) {
    auto game = request.at("game").get<std::string>(),
         version = request.at("version").get<std::string>();
    const auto device = request.value("device", std::string("rg-ds-plus"));
    const auto mode = request.value("mode", std::string("port"));
    if (mode != "port" && mode != "profile")
        throw std::runtime_error("Unsupported deployment mode.");
    const bool profile_only = mode == "profile";
    if (stock && !profile_only)
        throw std::runtime_error("Stock OS supports profile deployment only.");
    if (device != "rg-ds" && device != "rg-ds-plus")
        throw std::runtime_error("Unsupported console model.");
    if (!std::regex_match(game, std::regex("[a-z0-9]+(-[a-z0-9]+)*")) ||
        !std::regex_match(version, std::regex("[a-f0-9]{32}")))
        throw std::runtime_error("Invalid deployment identifier.");
    auto title = request.at("title").get<std::string>();
    if (title.empty() || title.find_first_of("/\r\n") != std::string::npos)
        throw std::runtime_error("Invalid game title.");
    auto rom = fs::path(request.at("rom").get<std::string>()),
         core = fs::path(request.at("core").get<std::string>());
    if (!profile_only && (!rom.is_absolute() || !core.is_absolute()))
        throw std::runtime_error("ROM and core paths must be absolute.");
    if (rom.string().find_first_of("\r\n") != std::string::npos ||
        core.string().find_first_of("\r\n") != std::string::npos)
        throw std::runtime_error("Paths cannot contain line breaks.");
    verify_console_payload(payload, request.at("files"));
    bool gba = game.rfind("gba-", 0) == 0, snes = game.rfind("snes-", 0) == 0;
    if (!gba && !snes)
        throw std::runtime_error("Unsupported console system.");
    const std::string package_prefix =
        std::string("profile/") + (gba ? "gba/" : "snes/") + game.substr(gba ? 4 : 5) + "/";
    for (auto it = request.at("files").begin(); it != request.at("files").end(); ++it) {
        const auto name = it.key();
        bool allowed = name == "bin/retro-canvas" || name == "bin/retro-canvas-console-launcher" ||
                       name == "profile/index.json" || name.rfind("profile/shared/", 0) == 0 ||
                       name.rfind(package_prefix, 0) == 0;
        auto ext = fs::path(name).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (!allowed || ext == ".srm" || ext == ".sav" || ext == ".state" || ext == ".gba" ||
            ext == ".sfc" || ext == ".smc" || ext == ".zip")
            throw std::runtime_error("Unexpected or private file in payload: " + name);
    }
    auto index = read(payload / "profile/index.json");
    if (!index.at("profiles").is_object() || index.at("profiles").size() != 1 ||
        !index.at("profiles").contains(game))
        throw std::runtime_error("Payload must contain only the selected game.");
    auto binary = payload / "bin/retro-canvas";
    auto info = console_check(payload, game, binary);
    if (info.at("title") != title)
        throw std::runtime_error("Game title does not match the profile.");
    auto layout = companion::resolve_layout(payload / "profile", game);
    auto profile = read(layout.parent_path() / "profile.json");
    if (!profile_only) {
        verify_console_rom(rom, profile.at("sha1").get<std::string>());
        if (!fs::is_regular_file(core) ||
            core.filename() != (gba ? "mgba_libretro.so" : "snes9x_libretro.so"))
            throw std::runtime_error("Matching console core is missing.");
    }
    if (request.contains("save") && !request.at("save").is_null()) {
        auto save = fs::path(request.at("save").get<std::string>());
        if (!save.is_absolute() || !fs::is_regular_file(save) ||
            save.string().find_first_of("\r\n") != std::string::npos)
            throw std::runtime_error("Save source is invalid.");
    }
    auto base = storage / (stock ? "profiles" : "retro-canvas-native") / game,
         versions = base / "versions", destination = versions / version;
    auto ports = storage / "roms/ports", port = ports / ("Retro Canvas - " + title + ".sh"),
         current = base / "current";
    if (!profile_only && !fs::is_directory(ports))
        throw std::runtime_error("Console ports directory is missing.");
    if (present(current) && !fs::is_symlink(fs::symlink_status(current)))
        throw std::runtime_error("Refusing to replace a non-symlink current directory.");
    constexpr const char *marker = "# retro-canvas managed test Port";
    const bool had_port = !profile_only && present(port);
    std::string previous_port_hash;
    if (had_port) {
        if (fs::is_symlink(fs::symlink_status(port)) || !fs::is_regular_file(port) ||
            read_text(port).find(marker) == std::string::npos)
            throw std::runtime_error("Refusing to replace an unmanaged Port: " + port.string() +
                                     ". The existing file was left unchanged. Check it and move or "
                                     "rename it before retrying if it is no longer needed.");
        previous_port_hash = sha256_file(port);
    }
    if ((present(base) && fs::is_symlink(fs::symlink_status(base))) ||
        (present(versions) && fs::is_symlink(fs::symlink_status(versions))))
        throw std::runtime_error("Deployment directories must not be symlinks.");
    fs::create_directories(versions);
    if (!fs::create_directory(destination))
        throw std::runtime_error("Deployment version already exists.");
    fs::path temporary_port = ports / (".retro-port-" + version),
             link = base / ("current-" + version), rollback = base / ("rollback-" + version);
    auto previous =
        fs::is_symlink(fs::symlink_status(current)) ? fs::read_symlink(current) : fs::path{};
    bool activated = false, committed = false, owned_port = false, owned_link = false,
         owned_rollback = false, owned_backup = false;
    auto backup = base / ("port-before-" + version + ".sh");
    try {
        for (auto it = request.at("files").begin(); it != request.at("files").end(); ++it) {
            auto relative = safe_relative(it.key()), target = destination / relative;
            fs::create_directories(target.parent_path());
            fs::copy_file(payload / relative, target);
            if (sha256_file(target) != it.value().get<std::string>())
                throw std::runtime_error("Copied payload checksum mismatch.");
        }
        auto installed_binary = destination / "bin/retro-canvas";
        fs::permissions(installed_binary, fs::perms::owner_read | fs::perms::owner_write |
                                              fs::perms::owner_exec | fs::perms::group_read |
                                              fs::perms::group_exec | fs::perms::others_read |
                                              fs::perms::others_exec);
        auto installed_layout = companion::resolve_layout(destination / "profile", game);
        validate(installed_binary, installed_layout);
        write(destination / "launch.json", request.dump(2) + "\n");
        write(destination / "deployment.json",
              Json{{"previous", previous.empty() ? Json() : Json(previous.string())},
                   {"port", port.string()}}
                      .dump(2) +
                  "\n");
        if (had_port) {
            fs::copy_file(port, backup);
            owned_backup = true;
        }
        // Legacy Ports use a separate launcher; profile deployments never modify Ports.
        if (!profile_only) {
            auto launcher = destination / "bin/retro-canvas-console-launcher";
            if (!fs::is_regular_file(launcher))
                throw std::runtime_error("Native console launcher is not present in the payload.");
            verify_console_binary(launcher);
            fs::permissions(launcher, fs::perms::owner_read | fs::perms::owner_write |
                                          fs::perms::owner_exec | fs::perms::group_read |
                                          fs::perms::group_exec | fs::perms::others_read |
                                          fs::perms::others_exec);
            auto prepared_port = destination / "port.sh";
            write(prepared_port,
                  std::string("#!/bin/sh\n") + marker + "\nexec " +
                      quote((current / "bin/retro-canvas-console-launcher").string()) +
                      " --launch-config " + quote((current / "launch.json").string()) +
                      " \"$@\"\n");
            fs::copy_file(prepared_port, temporary_port, fs::copy_options::none);
            owned_port = true;
            fs::permissions(temporary_port, fs::perms::owner_read | fs::perms::owner_write |
                                                fs::perms::owner_exec | fs::perms::group_read |
                                                fs::perms::group_exec | fs::perms::others_read |
                                                fs::perms::others_exec);
        }
        if (previous.empty() ? present(current)
                             : (!fs::is_symlink(fs::symlink_status(current)) ||
                                fs::read_symlink(current) != previous))
            throw std::runtime_error("Current version changed during deployment.");
        fs::create_symlink(destination, link);
        owned_link = true;
        fs::rename(link, current);
        owned_link = false;
        activated = true;
        if (checkpoint)
            checkpoint("activated");
        if (profile_only) {
            committed = true;
            return;
        }
        if (had_port ? (!fs::is_regular_file(port) || fs::is_symlink(fs::symlink_status(port)) ||
                        sha256_file(port) != previous_port_hash)
                     : present(port))
            throw std::runtime_error("Port changed during deployment.");
        fs::rename(temporary_port, port);
        owned_port = false;
        committed = true;
    } catch (...) {
        if (activated && !committed) {
            try {
                if (previous.empty())
                    fs::remove(current);
                else {
                    fs::create_symlink(previous, rollback);
                    owned_rollback = true;
                    fs::rename(rollback, current);
                    owned_rollback = false;
                }
            } catch (...) {
                throw std::runtime_error(
                    "Rollback failed; deployment files were preserved for recovery at " +
                    destination.string());
            }
        }
        std::error_code ignored;
        if (owned_port)
            fs::remove(temporary_port, ignored);
        if (owned_link)
            fs::remove(link, ignored);
        if (owned_rollback)
            fs::remove(rollback, ignored);
        if (owned_backup && !committed)
            fs::remove(backup, ignored);
        if (!committed)
            fs::remove_all(destination, ignored);
        throw;
    }
}
} // namespace cli
