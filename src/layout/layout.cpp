#include "layout.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace companion {
namespace {
Json document(const std::filesystem::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("cannot open " + path.string());
    try {
        Json j;
        in >> j;
        return j;
    } catch (const std::exception &e) {
        throw std::runtime_error(path.string() + ": " + e.what());
    }
}

void keys(const Json &value, const std::set<std::string> &allowed) {
    if (!value.is_object())
        throw std::runtime_error("expected an object");
    for (auto it = value.begin(); it != value.end(); ++it)
        if (!allowed.count(it.key()))
            throw std::runtime_error("unknown property: " + it.key());
}

int number(const Json &j, const char *key, int low, int high) {
    const auto &v = j.at(key);
    if (!v.is_number_integer())
        throw std::runtime_error(std::string(key) + " must be an integer");
    auto n = v.get<int64_t>();
    if (n < low || n > high)
        throw std::runtime_error(std::string(key) + " outside allowed range");
    return static_cast<int>(n);
}

Color color(const Json &j) {
    auto s = j.get<std::string>();
    if ((s.size() != 7 && s.size() != 9) || s[0] != '#' ||
        !std::all_of(s.begin() + 1, s.end(), [](unsigned char c) { return std::isxdigit(c); }))
        throw std::runtime_error("color must be #RRGGBB or #RRGGBBAA");
    Color result{0, 0, 0, 255};
    for (size_t i = 0; i < (s.size() - 1) / 2; ++i)
        result[i] = static_cast<uint8_t>(std::stoul(s.substr(1 + i * 2, 2), nullptr, 16));
    return result;
}

std::filesystem::path relative_file(const std::filesystem::path &root, const std::string &name) {
    std::filesystem::path rel(name);
    if (rel.empty() || rel.is_absolute())
        throw std::runtime_error("asset path must be relative");
    for (const auto &part : rel)
        if (part == "..")
            throw std::runtime_error("asset path cannot contain ..");
    auto base = std::filesystem::canonical(root), file = std::filesystem::canonical(base / rel);
    auto in_root = file.lexically_relative(base);
    if (in_root.empty() || *in_root.begin() == ".." || !std::filesystem::is_regular_file(file))
        throw std::runtime_error("asset must be a file inside its directory");
    return file;
}

bool identifier(const std::string &key) {
    return !key.empty() && std::all_of(key.begin(), key.end(), [](unsigned char ch) {
        return std::isalnum(ch) || ch == '_';
    });
}

struct Token {
    std::string key, format;
};

Token token(const std::string &text) {
    auto split = text.find(':');
    Token t{text.substr(0, split), split == std::string::npos ? "" : text.substr(split + 1)};
    if (!identifier(t.key) || (t.format != "" && t.format != "02" && t.format != "hex4"))
        throw std::runtime_error("invalid text binding: {" + text + "}");
    return t;
}

std::set<std::string> bindings(const std::string &pattern) {
    std::set<std::string> result;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '}')
            throw std::runtime_error("unmatched } in text");
        if (pattern[i] != '{')
            continue;
        auto end = pattern.find('}', i + 1);
        if (end == std::string::npos)
            throw std::runtime_error("unmatched { in text");
        auto t = token(pattern.substr(i + 1, end - i - 1));
        if ((t.key == "title" || t.key == "state" || t.key == "error") && !t.format.empty())
            throw std::runtime_error("numeric format used on " + t.key);
        result.insert(t.key);
        i = end;
    }
    return result;
}

void workshop_values(const Json &j, Sample &sample) {
    if (!j.is_object())
        throw std::runtime_error("workshop values must be an object");
    for (auto it = j.begin(); it != j.end(); ++it) {
        if (!identifier(it.key()))
            throw std::runtime_error("invalid workshop field name");
        if (it.value().is_number_integer()) {
            sample.values[it.key()] = it.value().get<int64_t>();
        } else if (it.value().is_string()) {
            auto value = it.value().get<std::string>();
            if (value.size() > 128 || value.find('\0') != std::string::npos)
                throw std::runtime_error("invalid workshop text");
            sample.text_values[it.key()] = value;
        } else
            throw std::runtime_error("workshop values must be integers or text");
    }
}

} // namespace

Layout load_layout(const std::filesystem::path &path, const std::filesystem::path &assets) {
    try {
        auto j = document(path);
        Layout layout;
        layout.asset_directory = std::filesystem::absolute(path).parent_path();
        if (!assets.empty() && !std::filesystem::exists(layout.asset_directory / "components.json"))
            layout.asset_directory =
                resolve_layout(assets, j.at("profile").get<std::string>()).parent_path();
        j = expand_components(j, layout.asset_directory / "layout.json", &layout);
        keys(j, {"canvas", "elements"});
        const auto &canvas = j.at("canvas");
        keys(canvas, {"width", "height", "background-color", "background-image"});
        layout.native_pixels = true;
        layout.path = std::filesystem::absolute(path);
        layout.width = number(canvas, "width", 1, 4096);
        layout.height = number(canvas, "height", 1, 4096);
        if (layout.width > ScreenWidth || layout.height > ScreenHeight)
            throw std::runtime_error("canvas exceeds fixed 320x240 device screen");
        if (canvas.contains("background-color"))
            layout.background = color(canvas.at("background-color"));
        if (canvas.contains("background-image")) {
            auto name = canvas.at("background-image").get<std::string>();
            auto root = std::filesystem::exists(layout.path.parent_path() / name)
                            ? layout.path.parent_path()
                            : layout.asset_directory;
            if (png_dimensions(root, name) != std::make_pair(layout.width, layout.height))
                throw std::runtime_error(
                    "background-image PNG must match canvas dimensions exactly; no stretching");
            layout.background_image = relative_file(root, name);
        }
        const auto &elements = j.at("elements");
        if (!elements.is_array() || elements.size() > 256)
            throw std::runtime_error("expected at most 256 elements");
        std::set<std::string> ids;
        for (const auto &e : elements) {
            Element out;
            out.id = e.at("id").get<std::string>();
            out.type = e.at("type").get<std::string>();
            if (!identifier(out.id) || !ids.insert(out.id).second)
                throw std::runtime_error("invalid or duplicate element id: " + out.id);
            std::set<std::string> allowed{"id", "type", "x", "y", "visible", "when"};
            if (out.type == "text")
                allowed.insert({"text", "scale", "color"});
            else if (out.type == "image_bar")
                allowed.insert(
                    {"width", "height", "field", "maximum", "file", "empty_file", "tile_width"});
            else if (out.type == "image")
                allowed.insert({"width", "height", "file"});
            else if (out.type == "state_image")
                allowed.insert({"width", "height", "field", "states"});
            else
                throw std::runtime_error("unknown element type: " + out.type);
            keys(e, allowed);
            out.visibility =
                e.value("visible",
                        (out.type == "image_bar" || out.type == "state_image") ? "data" : "always");
            if (out.visibility != "always" && out.visibility != "data" && out.visibility != "empty")
                throw std::runtime_error("invalid visibility");
            if (e.contains("when")) {
                keys(e.at("when"), {"field", "equals"});
                out.condition_field = e.at("when").at("field");
                if (!identifier(out.condition_field) ||
                    !e.at("when").at("equals").is_number_integer())
                    throw std::runtime_error("invalid component condition");
                out.condition_value = e.at("when").at("equals").get<int64_t>();
            }
            out.x = number(e, "x", 0, layout.width - 1);
            out.y = number(e, "y", 0, layout.height - 1);
            if (out.type == "text") {
                out.text = e.at("text").get<std::string>();
                out.scale = number(e, "scale", 1, 16);
                out.color = color(e.at("color"));
                if (out.text.size() > 1024 || out.y + 5 * out.scale > layout.height)
                    throw std::runtime_error("text outside canvas or too long");
                for (const auto &key : bindings(out.text))
                    if (key != "title" && key != "state" && key != "error" &&
                        out.visibility != "data")
                        throw std::runtime_error("game-value text must use visible: data");
            } else {
                out.width = number(e, "width", 1, layout.width - out.x);
                out.height = number(e, "height", 1, layout.height - out.y);
                if (out.type == "image" || out.type == "image_bar") {
                    out.image = relative_file(layout.asset_directory, e.at("file"));
                    if (out.image.extension() != ".png")
                        throw std::runtime_error("image must be a PNG");
                }
                if (out.type == "state_image") {
                    out.field = e.at("field");
                    if (!identifier(out.field) || out.visibility != "data" ||
                        !e.at("states").is_object() || e.at("states").empty())
                        throw std::runtime_error("invalid state image");
                    for (const auto &[value, file] : e.at("states").items()) {
                        size_t used = 0;
                        auto v = std::stoll(value, &used);
                        if (used != value.size() || out.states.count(v))
                            throw std::runtime_error("invalid or duplicate state value");
                        auto image = relative_file(layout.asset_directory, file.get<std::string>());
                        if (image.extension() != ".png")
                            throw std::runtime_error("state image must be PNG");
                        out.states[v] = image;
                    }
                }
                if (out.type == "image_bar") {
                    out.field = e.at("field");
                    out.maximum = e.at("maximum");
                    out.empty_image = relative_file(layout.asset_directory, e.at("empty_file"));
                    if (out.empty_image.extension() != ".png")
                        throw std::runtime_error("image must be a PNG");
                    if (e.contains("tile_width"))
                        out.tile_width = number(e, "tile_width", 1, out.width);
                    if (!identifier(out.field) || !identifier(out.maximum) ||
                        out.visibility != "data")
                        throw std::runtime_error(
                            "bar requires field/maximum bindings and visible: data");
                }
            }
            layout.elements.push_back(std::move(out));
        }
        return layout;
    } catch (const std::exception &e) {
        throw std::runtime_error(path.string() + ": " + e.what());
    }
}

std::filesystem::path resolve_layout(const std::filesystem::path &assets,
                                     const std::string &profile) {
    auto j = document(assets / "index.json");
    // Older Command Center workspaces stored badges in this optional index field.
    keys(j, {"version", "default", "profiles", "initials"});
    if (j.contains("initials") && !j.at("initials").is_object())
        throw std::runtime_error("initials must be an object");
    number(j, "version", 1, 1);
    if (!j.at("profiles").is_object())
        throw std::runtime_error("profiles must be an object");
    if (!profile.empty() && !j.at("profiles").contains(profile)) {
        std::string message = "no layout for profile: " + profile +
                              "\nProfile IDs include the system before the game name (e.g. "
                              "gba-metroid-fusion or snes-super-metroid).";
        const auto suffix = "-" + profile;
        std::vector<std::string> matches;
        for (auto it = j.at("profiles").begin(); it != j.at("profiles").end(); ++it) {
            const auto name = it.key();
            if (name.size() > suffix.size() &&
                name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
                matches.push_back(name);
        }
        if (!matches.empty()) {
            message += "\nAvailable matching profile";
            if (matches.size() != 1)
                message += "s";
            message += ": ";
            for (size_t i = 0; i < matches.size(); ++i) {
                if (i)
                    message += ", ";
                message += matches[i];
            }
        }
        throw std::runtime_error(message);
    }
    auto name = profile.empty() ? j.at("default").get<std::string>()
                                : j.at("profiles").at(profile).get<std::string>();
    return relative_file(assets, name);
}

bool visible(const Element &e, const Sample &sample) {
    const bool data = !sample.values.empty();
    if (!e.condition_field.empty()) {
        auto found = sample.values.find(e.condition_field);
        if (found == sample.values.end() || found->second != e.condition_value)
            return false;
    }
    if (e.type == "state_image") {
        auto found = sample.values.find(e.field);
        if (found == sample.values.end() || !e.states.count(found->second))
            return false;
    }
    return e.visibility == "always" || (e.visibility == "data" && data) ||
           (e.visibility == "empty" && !data);
}

std::string format_text(const std::string &pattern, const Sample &sample) {
    bindings(pattern);
    std::string result;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] != '{') {
            result += pattern[i];
            continue;
        }
        auto end = pattern.find('}', i + 1);
        auto t = token(pattern.substr(i + 1, end - i - 1));
        if (t.key == "title")
            result += sample.title;
        else if (t.key == "state")
            result += sample.state;
        else if (t.key == "error")
            result += sample.error;
        else {
            auto text = sample.text_values.find(t.key);
            if (text != sample.text_values.end()) {
                if (!t.format.empty())
                    throw std::runtime_error("numeric format used on " + t.key);
                result += text->second;
                i = end;
                continue;
            }
            auto found = sample.values.find(t.key);
            if (found == sample.values.end())
                throw std::runtime_error("missing layout field: " + t.key);
            std::ostringstream out;
            if (t.format == "02")
                out << std::setfill('0') << std::setw(2);
            if (t.format == "hex4")
                out << std::hex << std::uppercase << std::setfill('0') << std::setw(4);
            out << found->second;
            result += out.str();
        }
        i = end;
    }
    return result;
}

std::filesystem::path workspace_sample_data_directory(const std::filesystem::path &workspace) {
    const auto current = workspace / "sample-data";
    if (std::filesystem::exists(current))
        return current;
    const auto legacy = workspace / "workshop/sample-data";
    return std::filesystem::exists(legacy) ? legacy : current;
}

std::filesystem::path sample_data_path(const std::filesystem::path &directory,
                                       const std::string &profile) {
    if (profile.empty() || !std::all_of(profile.begin(), profile.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '-' || c == '_';
        }))
        throw std::runtime_error("invalid sample data profile");
    const auto name = profile + ".json";
    std::vector<std::filesystem::path> matches;
    if (std::filesystem::is_regular_file(directory / name))
        matches.push_back(directory / name);
    if (std::filesystem::is_directory(directory))
        for (const auto &entry : std::filesystem::directory_iterator(directory))
            if (entry.is_directory() && std::filesystem::is_regular_file(entry.path() / name))
                matches.push_back(entry.path() / name);
    if (matches.size() != 1)
        throw std::runtime_error(matches.empty() ? "sample data not found: " + profile
                                                 : "ambiguous sample data profile: " + profile);
    return matches.front();
}

Sample load_sample_data(const std::filesystem::path &path) {
    auto j = document(path);
    keys(j, {"version", "profile", "title", "values", "state", "error"});
    number(j, "version", 1, 1);
    Sample sample;
    sample.profile = j.at("profile");
    sample.title = j.at("title").get<std::string>() + " - SIMULATED";
    workshop_values(j.at("values"), sample);
    if (sample.values.empty())
        throw std::runtime_error("workshop data must contain game values");
    sample.state = j.value("state", "WORKSHOP");
    sample.error = j.value("error", "");
    const std::set<std::string> states{"WORKSHOP", "DEMO",    "LIVE",        "MAP",
                                       "PAUSED",   "WAITING", "DISCONNECTED"};
    if (!states.count(sample.state))
        throw std::runtime_error("invalid workshop state");
    if (sample.state == "WAITING" || sample.state == "DISCONNECTED") {
        sample.values.clear();
        sample.text_values.clear();
    }
    return sample;
}

void validate_sample_data(const Layout &layout, const std::filesystem::path &path) {
    const auto sample = load_sample_data(path);
    if (!layout.profile.empty() && sample.profile != layout.profile)
        throw std::runtime_error("layout and workshop profile mismatch");
    for (const auto &e : layout.elements)
        if (visible(e, sample)) {
            if (!sample.values.empty() &&
                ((!e.condition_field.empty() && !sample.values.count(e.condition_field)) ||
                 (e.type == "state_image" && !sample.values.count(e.field))))
                throw std::runtime_error("missing state/condition workshop field");
            if (e.type == "text")
                format_text(e.text, sample);
            if (e.type == "image_bar" &&
                (!sample.values.count(e.field) || !sample.values.count(e.maximum)))
                throw std::runtime_error("missing workshop field for bar " + e.id);
        }
}

} // namespace companion
