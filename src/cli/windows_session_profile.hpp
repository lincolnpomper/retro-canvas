#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>
namespace cli {
// The Windows launcher and its prerequisite checks must agree on the core name.
inline std::string windows_session_core(const nlohmann::json& profile) {
    const auto name = profile.at("windows_retroarch_session").at("core").get<std::string>();
    const auto path = std::filesystem::u8path(name);
    if (name.empty() || path != path.filename() || path.extension() != ".dll")
        throw std::runtime_error("Invalid Windows session profile.");
    return name;
}
}
