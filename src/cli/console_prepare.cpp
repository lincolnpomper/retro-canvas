#include "console_prepare.hpp"
#include "console_check.hpp"
#include "layout.hpp"
#include "sha256.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
bool allowed_file(const fs::path &path) {
    auto ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".json" || ext == ".lua" || ext == ".png";
}

void remote_path(const std::string &value, const std::string &name) {
    if (value.empty() || value.front() != '/' || value.find_first_of("\r\n") != std::string::npos ||
        value.find('\0') != std::string::npos)
        throw std::runtime_error(name + " must be an absolute console path without line breaks.");
}

void write(const fs::path &path, const std::string &value) {
    std::ofstream out(path, std::ios::binary);
    out << value;
    if (!out)
        throw std::runtime_error("Cannot write " + path.string());
}
} // namespace

Json prepare_console(const fs::path &workspace, const std::string &game, const fs::path &renderer,
                     const fs::path &launcher, const fs::path &output, const std::string &version,
                     const std::string &rom, const std::string &core, const std::string &save,
                     const std::string &device, bool profile_only) {
    if (device != "rg-ds" && device != "rg-ds-plus")
        throw std::runtime_error("Unsupported console model.");
    if (!std::regex_match(version, std::regex("[a-f0-9]{32}")))
        throw std::runtime_error("Invalid deployment version.");
    if (!profile_only) {
        remote_path(rom, "ROM");
        remote_path(core, "Core");
    }
    if (!save.empty())
        remote_path(save, "Save");
    auto info = console_check(workspace, game, renderer);
    if (!profile_only)
        verify_console_binary(launcher);
    auto system = info.at("system").get<std::string>(),
         game_folder = game.substr(system.size() + 1);
    if (!profile_only &&
        fs::path(core).filename() != (system == "gba" ? "mgba_libretro.so" : "snes9x_libretro.so"))
        throw std::runtime_error("Core does not match the game system.");
    auto layout = companion::resolve_layout(workspace / "profile", game),
         package = layout.parent_path();
    auto canonical_package = fs::canonical(workspace / "profile" / system / game_folder);
    if (fs::canonical(package) != canonical_package || layout.filename() != "layout.json")
        throw std::runtime_error("Game index does not match the expected game layout.");
    auto destination = fs::absolute(output);
    auto relative_to_assets =
        fs::weakly_canonical(destination).lexically_relative(fs::canonical(workspace / "profile"));
    if (!relative_to_assets.empty() && *relative_to_assets.begin() != "..")
        throw std::runtime_error("Output cannot be inside the profile assets directory.");
    if (!fs::is_directory(destination.parent_path()))
        throw std::runtime_error("Output parent directory does not exist.");
    if (!fs::create_directory(destination))
        throw std::runtime_error("Output directory already exists; nothing was overwritten.");
    std::vector<fs::path> written;
    std::vector<fs::path> directories;
    auto payload = destination / "payload";
    try {
        Json files = Json::object();
        auto copy = [&](const fs::path &source, const fs::path &relative) {
            if (fs::is_symlink(fs::symlink_status(source)) || !fs::is_regular_file(source))
                throw std::runtime_error("Payload source must be a regular file: " +
                                         source.string());
            auto target = payload / relative;
            fs::create_directories(target.parent_path());
            fs::copy_file(source, target, fs::copy_options::none);
            written.push_back(target);
            files[relative.generic_string()] = sha256_file(target);
        };
        copy(renderer, "bin/retro-canvas");
        if (!profile_only)
            copy(launcher, "bin/retro-canvas-console-launcher");
        for (const auto &entry : fs::recursive_directory_iterator(package)) {
            if (entry.is_symlink())
                throw std::runtime_error("Game package symlinks are not supported.");
            if (entry.is_directory())
                continue;
            if (!entry.is_regular_file())
                throw std::runtime_error("Unsupported game package entry.");
            if (allowed_file(entry.path()))
                copy(entry.path(), fs::path("profile") / system / game_folder /
                                       entry.path().lexically_relative(package));
        }
        auto shared = workspace / "profile/shared";
        for (const auto &entry : fs::recursive_directory_iterator(shared)) {
            if (entry.is_symlink())
                throw std::runtime_error("Shared asset symlinks are not supported.");
            if (entry.is_directory())
                continue;
            if (!entry.is_regular_file())
                throw std::runtime_error("Unsupported shared asset entry.");
            if (allowed_file(entry.path()))
                copy(entry.path(),
                     fs::path("profile/shared") / entry.path().lexically_relative(shared));
        }
        auto index_path = payload / "profile/index.json";
        auto layout_relative = (fs::path(system) / game_folder / "layout.json").generic_string();
        write(index_path, Json{{"version", 1},
                               {"default", layout_relative},
                               {"profiles", {{game, layout_relative}}}}
                                  .dump(2) +
                              "\n");
        written.push_back(index_path);
        files["profile/index.json"] = sha256_file(index_path);
        Json request = {
            {"game", game},   {"version", version}, {"title", info.at("title")},
            {"rom", rom},     {"core", core},       {"save", save.empty() ? Json() : Json(save)},
            {"files", files}, {"device", device},   {"mode", profile_only ? "profile" : "port"}};
        auto request_file = destination / "request.json";
        write(request_file, request.dump(2) + "\n");
        written.push_back(request_file);
        return request;
    } catch (...) {
        std::error_code ignored;
        for (auto it = written.rbegin(); it != written.rend(); ++it)
            fs::remove(*it, ignored);
        if (fs::exists(destination)) {
            for (const auto &entry : fs::recursive_directory_iterator(
                     destination, fs::directory_options::skip_permission_denied))
                if (entry.is_directory() && !entry.is_symlink())
                    directories.push_back(entry.path());
            std::sort(directories.begin(), directories.end(), [](const auto &a, const auto &b) {
                return a.native().size() > b.native().size();
            });
            for (const auto &dir : directories)
                fs::remove(dir, ignored);
            fs::remove(destination, ignored);
        }
        throw;
    }
}
} // namespace cli
