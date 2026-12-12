#include "settings.hpp"
#include <fstream>
#include <regex>
#include <set>
namespace fs = std::filesystem;
using Json = nlohmann::json;

namespace {
constexpr const char *keys[] = {"workspace",    "test_sessions", "screenshots",
                                "console_host", "retroarch",     "retroarch_cores"};

std::string utf8(fs::path path) {
    const auto text = path.make_preferred().u8string();
    return {text.begin(), text.end()};
}

void validate_value(const std::string &key, const Json &entry) {
    if (!entry.is_string())
        throw std::runtime_error("Invalid setting: " + key);
    const auto &value = entry.get_ref<const std::string &>();
    if (value.empty() || value.find_first_of("\r\n") != std::string::npos ||
        value.find('\0') != std::string::npos)
        throw std::runtime_error("Invalid setting: " + key);
    if (key == "console_host") {
        static const std::regex host("[A-Za-z0-9_@.:-]+");
        if (value.front() == '-' || !std::regex_match(value, host))
            throw std::runtime_error("Invalid setting: " + key);
    } else if (!fs::u8path(value).is_absolute()) {
        throw std::runtime_error("Setting must be an absolute path: " + key);
    }
}

void validate(const Json &settings, bool complete) {
    if (!settings.is_object())
        throw std::runtime_error("Settings must be a JSON object.");
    for (const auto *key : keys) {
        auto entry = settings.find(key);
        if (entry != settings.end())
            validate_value(key, *entry);
        else if (complete)
            throw std::runtime_error(std::string("Missing setting: ") + key);
    }
    if (settings.contains("consoles")) {
        const auto &consoles = settings.at("consoles");
        if (!consoles.is_array() || consoles.size() > 32)
            throw std::runtime_error("Invalid console list.");
        std::set<std::string> hosts;
        for (const auto &console : consoles) {
            if (!console.is_object() || !console.contains("name") ||
                !console.at("name").is_string() || console.at("name").get<std::string>().empty() ||
                console.at("name").get<std::string>().find_first_of("\r\n") != std::string::npos ||
                !console.contains("host") || !console.contains("model") ||
                !console.at("model").is_string())
                throw std::runtime_error("Invalid console entry.");
            validate_value("console_host", console.at("host"));
            const auto host = console.at("host").get<std::string>();
            const auto model = console.at("model").get<std::string>();
            if (!hosts.insert(host).second || (model != "rg-ds" && model != "rg-ds-plus"))
                throw std::runtime_error("Duplicate console host or unsupported model.");
        }
    }
}
} // namespace

namespace cli {
Json settings_defaults(const fs::path &user_home, bool windows) {
    auto base = user_home / "Documents" / "Retro-Canvas";
    auto retroarch = windows ? user_home / "AppData/Roaming/RetroArch/retroarch.exe"
                             : fs::path("/Applications/RetroArch.app/Contents/MacOS/RetroArch");
    auto cores = windows ? user_home / "AppData/Roaming/RetroArch/cores"
                         : user_home / "Library/Application Support/RetroArch/cores";
    return {{"workspace", utf8(base)},
            {"test_sessions", utf8(base / "testing")},
            {"screenshots", utf8(base / "screenshots")},
            {"console_host", "rgdsplus.local"},
            {"consoles",
             Json::array({Json{
                 {"name", "RG DS Plus"}, {"host", "rgdsplus.local"}, {"model", "rg-ds-plus"}}})},
            {"retroarch", utf8(retroarch)},
            {"retroarch_cores", utf8(cores)}};
}

Json read_settings_file(const fs::path &file) {
    if (!fs::exists(fs::symlink_status(file)))
        return Json::object();
    if (!fs::is_regular_file(file))
        throw std::runtime_error("Settings must be a regular file.");
    std::ifstream input(file, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot read settings: " + utf8(file));
    auto stored = Json::parse(input);
    validate(stored, false);
    return stored;
}

Json effective_settings(const Json &defaults, const Json &stored) {
    validate(stored, false);
    auto result = defaults;
    for (const auto *key : keys)
        if (stored.contains(key))
            result[key] = stored.at(key);
    if (stored.contains("consoles"))
        result["consoles"] = stored.at("consoles");
    validate(result, true);
    return result;
}

Json read_settings(const fs::path &file, const fs::path &user_home, bool windows) {
    return effective_settings(settings_defaults(user_home, windows), read_settings_file(file));
}

Json merged_settings(const fs::path &file, const Json &settings) {
    validate(settings, true);
    auto result = read_settings_file(file);
    result.update(settings);
    return result;
}
} // namespace cli
