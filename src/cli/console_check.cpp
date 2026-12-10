#include "console_check.hpp"
#include "layout.hpp"
#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
Json read(const fs::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("Missing required file: " + path.string());
    return Json::parse(in);
}

void check_binary(const fs::path &binary) {
    std::ifstream in(binary, std::ios::binary);
    unsigned char h[20]{};
    in.read(reinterpret_cast<char *>(h), 20);
    if (in.gcount() != 20 || h[0] != 0x7f || h[1] != 'E' || h[2] != 'L' || h[3] != 'F' ||
        h[4] != 2 || h[5] != 1 || h[18] != 183 || h[19] != 0)
        throw std::runtime_error("Expected a Linux ARM64 ELF executable: " + binary.string());
}

void asset(const fs::path &root, const std::string &name) {
    fs::path rel = fs::u8path(name);
    if (rel.empty() || rel.is_absolute() || rel.has_root_name() ||
        std::find(rel.begin(), rel.end(), "..") != rel.end())
        throw std::runtime_error("Invalid asset path: " + name);
    auto target = fs::weakly_canonical(root / rel), package = fs::canonical(root),
         inside = target.lexically_relative(package);
    if (inside.empty() || *inside.begin() == ".." || !fs::is_regular_file(target))
        throw std::runtime_error("Missing or unsafe asset: " + name);
}
} // namespace

void verify_console_binary(const fs::path &binary) {
    check_binary(binary);
}

Json console_check(const fs::path &workspace, const std::string &game, const fs::path &binary) {
    if (!std::regex_match(game, std::regex("[a-z0-9]+(-[a-z0-9]+)*")))
        throw std::runtime_error("Invalid game ID.");
    bool gba = game.rfind("gba-", 0) == 0, snes = game.rfind("snes-", 0) == 0;
    if (!gba && !snes)
        throw std::runtime_error("Console game must be GBA or SNES.");
    verify_console_binary(binary);
    auto layout = companion::resolve_layout(workspace / "profile", game),
         package = layout.parent_path();
    auto profile = read(package / "profile.json");
    if (profile.value("id", std::string()) != game || !profile.contains("sha1") ||
        !profile.at("sha1").is_string() ||
        !std::regex_match(profile.at("sha1").get<std::string>(), std::regex("[A-Fa-f0-9]{40}")))
        throw std::runtime_error("Invalid game profile or SHA-1.");
    auto interpreter = profile.value("interpreter", std::string());
    if (interpreter.empty() || fs::path(interpreter).filename() != interpreter ||
        fs::path(interpreter).extension() != ".lua")
        throw std::runtime_error("No valid live interpreter configured.");
    asset(package, interpreter);
    if (!fs::is_regular_file(workspace / "profile/shared/font.png"))
        throw std::runtime_error("Shared font is missing.");
    auto catalog = read(package / "components.json");
    if (!catalog.at("components").is_object())
        throw std::runtime_error("Invalid component catalog.");
    for (const auto &item : catalog.at("components")) {
        for (const auto *key : {"file", "empty_file"})
            if (item.contains(key))
                asset(package, item.at(key).get<std::string>());
        if (item.contains("states"))
            for (const auto &state : item.at("states"))
                asset(package, state.get<std::string>());
    }
    auto title = profile.value("title", game);
    if (title.empty() || title.find_first_of("/\r\n") != std::string::npos)
        throw std::runtime_error("Invalid game title.");
    return {{"game", game},
            {"system", gba ? "gba" : "snes"},
            {"core", gba ? "mgba" : "snes9x"},
            {"extension", gba ? "gba" : "sfc"},
            {"title", title},
            {"binary", binary.string()},
            {"catalog_assets_checked", true}};
}
} // namespace cli
