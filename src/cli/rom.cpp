#include "rom.hpp"
#include "sha1.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
Json identify_rom(const fs::path &workspace, const fs::path &rom, const std::string &expected) {
    if (!fs::is_regular_file(rom))
        throw std::runtime_error("Provide an extracted ROM file.");
    auto hash = sha1_file(rom);
    std::ifstream file(workspace / "profile/index.json");
    if (!file)
        throw std::runtime_error("Cannot read game index.");
    Json index = Json::parse(file);
    if (!index.at("profiles").is_object())
        throw std::runtime_error("Invalid game index.");
    if (!expected.empty() && !index.at("profiles").contains(expected))
        throw std::runtime_error("Selected game is not registered: " + expected);
    Json matches = Json::array();
    auto check_profile = [&](const std::string &id) {
        auto layout = companion::resolve_layout(workspace / "profile", id);
        auto path = layout.parent_path() / "profile.json";
        if (!fs::is_regular_file(path)) {
            if (!expected.empty())
                throw std::runtime_error("Missing game profile: " + path.string());
            return;
        }
        std::ifstream in(path);
        Json profile = Json::parse(in);
        if (profile.value("id", std::string()) != id)
            throw std::runtime_error("Game profile ID does not match index: " + path.string());
        if (!profile.contains("sha1") && expected.empty())
            return;
        if (!profile.contains("sha1"))
            throw std::runtime_error("Missing SHA-1 in " + path.string());
        if (!profile.at("sha1").is_string())
            throw std::runtime_error("Invalid SHA-1 in " + path.string());
        auto candidate = profile.at("sha1").get<std::string>();
        if (!std::regex_match(candidate, std::regex("[0-9a-fA-F]{40}")))
            throw std::runtime_error("Invalid SHA-1 in " + path.string());
        std::transform(candidate.begin(), candidate.end(), candidate.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (candidate == hash)
            matches.push_back({{"id", id},
                               {"title", profile.value("title", id)},
                               {"has_interpreter", profile.contains("interpreter")}});
    };
    if (!expected.empty()) {
        check_profile(expected);
    } else {
        for (auto it = index.at("profiles").begin(); it != index.at("profiles").end(); ++it)
            check_profile(it.key());
    }
    if (matches.size() > 1)
        throw std::runtime_error("ROM SHA-1 matches multiple profiles; cannot choose safely.");
    bool matched = !matches.empty();
    Json result = {{"sha1", hash}, {"matched", matched}, {"expected", expected}};
    if (!matches.empty())
        result["game"] = matches[0];
    return result;
}
} // namespace cli
