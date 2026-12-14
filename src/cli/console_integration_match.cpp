#include "console_integration_match.hpp"
#include "console_rom.hpp"
#include "companion.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>
#include <stdexcept>

namespace fs = std::filesystem;

namespace cli {

std::optional<InstalledProfile> match_installed_profile(const fs::path &deployments,
                                                        const fs::path &rom) {
    std::optional<InstalledProfile> matched;
    std::error_code size_error;
    auto extension = rom.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == ".7z")
        return matched;
    auto size = fs::file_size(rom, size_error);
    if (size_error || !size || size > (extension == ".zip" ? 256U : 64U) * 1024 * 1024)
        return matched;
    if (!fs::is_directory(deployments))
        return matched;
    for (const auto &entry : fs::directory_iterator(deployments)) {
        const auto name = entry.path().filename().string();
        if (!entry.is_directory() || entry.is_symlink() ||
            !std::regex_match(name, std::regex("(gba|snes)-[a-z0-9]+(-[a-z0-9]+)*")))
            continue;
        const auto current = entry.path() / "current", versions = entry.path() / "versions";
        if (!fs::is_symlink(fs::symlink_status(current)) || !fs::is_directory(versions))
            continue;
        std::error_code error;
        const auto root = fs::canonical(current, error);
        if (error || root.parent_path() != fs::canonical(versions, error) || error)
            continue;
        std::ifstream launch_file(root / "launch.json");
        if (!launch_file)
            continue;
        const auto launch = companion::Json::parse(launch_file);
        if (launch.value("game", std::string()) != name)
            throw std::runtime_error("Installed game identity does not match its directory.");
        const auto separator = name.find('-');
        const auto profile_file = root / "profile" / name.substr(0, separator) /
                                  name.substr(separator + 1) / "profile.json";
        std::ifstream profile_stream(profile_file);
        if (!profile_stream)
            throw std::runtime_error("Installed game profile is unavailable.");
        const auto profile = companion::Json::parse(profile_stream);
        if (profile.value("id", std::string()) != name)
            throw std::runtime_error("Installed profile identity does not match its directory.");
        const auto device = launch.value("device", std::string("rg-ds-plus"));
        if (device != "rg-ds" && device != "rg-ds-plus")
            throw std::runtime_error("Installed profile has an unsupported console model.");
        try {
            verify_console_single_rom(rom, profile.at("sha1").get<std::string>());
        } catch (const std::runtime_error &error) {
            const std::string message = error.what();
            if (message == "ROM SHA-1 does not match this profile." ||
                message == "ZIP must contain exactly one ROM matching this profile.")
                continue;
            throw;
        }
        if (matched)
            throw std::runtime_error("ROM matches more than one installed profile.");
        matched = InstalledProfile{name, device, root};
    }
    return matched;
}
} // namespace cli
