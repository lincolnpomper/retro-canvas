#include "catalog.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>

namespace fs = std::filesystem;
using companion::Json;

namespace {
bool inside(const fs::path &root, const fs::path &path) {
    std::error_code ec;
    const auto resolved = fs::weakly_canonical(path, ec);
    if (ec)
        return false;
    const auto relative = resolved.lexically_relative(root);
    return !relative.empty() && relative != "." && !relative.has_root_path() &&
           *relative.begin() != "..";
}

bool regular(const fs::path &path) {
    std::error_code ec;
    return fs::is_regular_file(path, ec);
}

std::string title_from_id(const std::string &id) {
    auto text = id.substr(id.find('-') + 1);
    bool first = true;
    for (auto &ch : text) {
        if (ch == '-')
            ch = ' ';
        else if (first)
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        first = ch == ' ';
    }
    return text;
}

std::string string_or(const Json &object, const char *key, const std::string &fallback) {
    auto value = object.find(key);
    return value != object.end() && value->is_string() &&
                   !value->get_ref<const std::string &>().empty()
               ? value->get<std::string>()
               : fallback;
}
} // namespace

namespace cli {
Json game_catalog(const fs::path &workspace, const std::string &selected) {
    const auto root = fs::canonical(workspace);
    const auto assets = root / "profile";
    const auto index_path = assets / "index.json";
    if (!inside(root, index_path) || !regular(index_path))
        throw std::runtime_error("Cannot read profile/index.json inside the workspace.");
    std::ifstream input(index_path);
    const auto index = Json::parse(input);
    if (!index.is_object() || index.value("version", Json{}) != 1 || !index.contains("profiles") ||
        !index["profiles"].is_object())
        throw std::runtime_error("Invalid game catalog index.");
    if (!selected.empty() && !index["profiles"].contains(selected))
        throw std::runtime_error("Selected game is not registered: " + selected);

    auto entries = Json::array();
    const std::regex game_id("[a-z0-9]+(-[a-z0-9]+)+");
    const auto profile_root = fs::weakly_canonical(assets);
    for (const auto &entry : index["profiles"].items()) {
        const auto &id = entry.key();
        if (!selected.empty() && id != selected)
            continue;
        auto system = id.substr(0, id.find('-'));
        std::transform(system.begin(), system.end(), system.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        Json game = {{"id", id},
                     {"title", title_from_id(id)},
                     {"system", system},
                     {"initials", nullptr},
                     {"layout", nullptr},
                     {"sample", nullptr},
                     {"warnings", Json::array()},
                     {"missing_files", Json::array()},
                     {"workshop_ready", false},
                     {"live_assets_ready", false},
                     {"windows_game_test", false},
                     {"macos_game_test", false},
                     {"windows_legacy_profile", false}};
        auto warn = [&](const char *code, const fs::path &path) {
            game["warnings"].push_back({{"code", code}, {"path", path.generic_u8string()}});
            if (std::string(code) == "missing_file")
                game["missing_files"].push_back(path.generic_u8string());
        };
        auto check_file = [&](const fs::path &relative) {
            if (!inside(root, root / relative)) {
                warn("outside_workspace", relative);
                return false;
            }
            if (!regular(root / relative)) {
                warn("missing_file", relative);
                return false;
            }
            return true;
        };
        const auto name =
            entry.value().is_string() ? entry.value().get<std::string>() : std::string{};
        const bool portable = !name.empty() && name.find_first_of("\\:\r\n") == std::string::npos &&
                              name.find('\0') == std::string::npos;
        const auto layout = portable ? fs::u8path(name) : fs::path{};
        if (!std::regex_match(id, game_id) || layout.empty() || layout.has_root_path() ||
            layout.extension() != ".json" || layout.parent_path().empty() ||
            std::find(layout.begin(), layout.end(), "..") != layout.end() ||
            !inside(profile_root, assets / layout) || !inside(root, assets / layout)) {
            warn("invalid_entry", "profile/index.json");
            entries.push_back(std::move(game));
            continue;
        }
        game["layout"] = layout.generic_u8string();
        const auto folder = fs::path("profile") / layout.parent_path();
        const bool has_layout = check_file(fs::path("profile") / layout);
        const bool has_components = check_file(folder / "components.json");
        const bool has_font = check_file("profile/shared/font.png");
        const auto sample_root =
            companion::workspace_sample_data_directory(root).lexically_relative(root);
        bool has_sample = false;
        if (inside(root, root / sample_root)) {
            try {
                const auto sample = companion::sample_data_path(root / sample_root, id);
                const auto relative = sample.lexically_relative(root);
                has_sample = check_file(relative);
                if (has_sample)
                    game["sample"] = relative.generic_u8string();
            } catch (const std::exception &) {
                // Lookup also rejects ambiguous sample files.
                warn("sample_unavailable", sample_root / (id + ".json"));
            }
        } else
            warn("outside_workspace", sample_root);
        game["workshop_ready"] = has_layout && has_components && has_font && has_sample;
        game["live_assets_ready"] = has_layout && has_components && has_font;

        const auto profile_path = folder / "profile.json";
        const auto badges = index.find("initials");
        if (badges != index.end() && badges->is_object()) {
            const auto badge = string_or(*badges, id.c_str(), {});
            if (!badge.empty())
                game["initials"] = badge;
        }
        if (check_file(profile_path)) {
            std::ifstream profile_file(root / profile_path);
            const auto profile = Json::parse(profile_file, nullptr, false);
            if (!profile.is_object() || string_or(profile, "id", {}) != id)
                warn("invalid_profile", profile_path);
            else {
                game["title"] = string_or(profile, "title", game["title"].get<std::string>());
                const auto initials = string_or(profile, "initials", {});
                if (!initials.empty())
                    game["initials"] = initials;
                auto capabilities = profile.find("capabilities");
                if (capabilities != profile.end() && capabilities->is_object()) {
                    auto mac = capabilities->find("macos");
                    if (mac != capabilities->end() && mac->is_object())
                        game["macos_game_test"] = mac->value("game_test", Json{}) == true;
                }
                const auto interpreter = string_or(profile, "interpreter", {});
                const auto script = fs::u8path(interpreter);
                const bool valid_interpreter =
                    !interpreter.empty() && script == script.filename() &&
                    script.extension() == ".lua" && inside(root, root / folder / script) &&
                    regular(root / folder / script);
                game["windows_game_test"] = (system == "SNES" || system == "GBA") &&
                                            valid_interpreter && profile.contains("sha1") &&
                                            profile["sha1"].is_string();
            }
        }
        entries.push_back(std::move(game));
    }
    return {{"version", 1}, {"games", std::move(entries)}};
}
} // namespace cli
