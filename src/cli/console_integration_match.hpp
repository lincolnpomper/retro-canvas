#pragma once
#include <filesystem>
#include <optional>
#include <string>

namespace cli {
struct InstalledProfile {
    std::string game;
    std::string device;
    std::filesystem::path root;
};

// Match a normal-launch ROM to exactly one installed, versioned game profile.
std::optional<InstalledProfile> match_installed_profile(const std::filesystem::path &deployments,
                                                        const std::filesystem::path &rom);
} // namespace cli
