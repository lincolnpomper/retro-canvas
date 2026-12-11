#include "game_preferences_store.hpp"
#include <fstream>
#include <regex>
#include <stdexcept>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
bool valid_id(const std::string &id) {
    static const std::regex pattern("[a-z0-9]+(-[a-z0-9]+)*");
    return std::regex_match(id, pattern);
}

bool valid_path(const json &value) {
    if (!value.is_string())
        return false;
    const auto &text = value.get_ref<const std::string &>();
    return !text.empty() && text.find_first_of("\r\n") == std::string::npos &&
           text.find('\0') == std::string::npos && fs::u8path(text).is_absolute();
}

bool valid_scale(const json &value) {
    if (value.is_number_unsigned()) {
        const auto scale = value.get<json::number_unsigned_t>();
        return scale >= 1 && scale <= 6;
    }
    if (!value.is_number_integer())
        return false;
    const auto scale = value.get<json::number_integer_t>();
    return scale >= 1 && scale <= 6;
}

void validate_entry(const std::string &id, const json &entry) {
    if (!valid_id(id))
        throw std::runtime_error("Invalid game ID in game test settings: " + id);
    if (!entry.is_object() || !entry.contains("rom") || !valid_path(entry["rom"]) ||
        (entry.contains("save") && !entry["save"].is_null() && !valid_path(entry["save"])) ||
        !entry.contains("scale") || !valid_scale(entry["scale"]))
        throw std::runtime_error("Invalid game test settings for " + id + ".");
}
} // namespace

namespace cli {
json read_game_preferences(const fs::path &file) {
    if (!fs::exists(fs::symlink_status(file)))
        return json::object();
    if (!fs::is_regular_file(file))
        throw std::runtime_error("Game test settings must be a regular file.");
    std::ifstream input(file, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot read game test settings.");
    auto values = json::parse(input);
    if (!values.is_object())
        throw std::runtime_error("Game test settings must be a JSON object.");
    for (const auto &entry : values.items())
        validate_entry(entry.key(), entry.value());
    return values;
}

json merged_game_preferences(const fs::path &file, const std::string &game,
                             const json &preference) {
    validate_entry(game, preference);
    auto values = read_game_preferences(file);
    auto &entry = values[game];
    entry["rom"] = preference["rom"];
    entry["save"] = preference.value("save", json{});
    entry["scale"] = preference["scale"];
    return values;
}
} // namespace cli
