#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>

namespace cli {
// The Windows launcher and its prerequisite checks must agree on the core name.
inline std::string windows_session_core(const nlohmann::json &profile) {
    const auto id = profile.at("id").get<std::string>();
    if (id.rfind("snes-", 0) == 0)
        return "snes9x_libretro.dll";
    if (id.rfind("gba-", 0) == 0)
        return "mgba_libretro.dll";
    throw std::runtime_error("Invalid Windows session profile.");
}
} // namespace cli
