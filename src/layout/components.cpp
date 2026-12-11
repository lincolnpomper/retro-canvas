#include "layout.hpp"
#include <fstream>
#include <algorithm>
#include <regex>

namespace companion {
namespace {
Json read(const std::filesystem::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("cannot open " + path.string());
    Json j;
    in >> j;
    return j;
}

void only(const Json &j, const std::set<std::string> &allowed) {
    if (!j.is_object())
        throw std::runtime_error("expected component object");
    for (auto it = j.begin(); it != j.end(); ++it)
        if (!allowed.count(it.key()))
            throw std::runtime_error("component layout does not allow " + it.key());
}

void editor_name(const Json &entry) {
    static const std::regex pattern("^[a-z][A-Za-z0-9]{0,47}$");
    if (entry.contains("name") && (!entry.at("name").is_string() ||
                                   !std::regex_match(entry.at("name").get<std::string>(), pattern)))
        throw std::runtime_error(
            "editor name must be 1..48 alphanumeric characters starting with a lowercase letter");
}
} // namespace

std::pair<int, int> png_dimensions(const std::filesystem::path &root, const std::string &name) {
    std::filesystem::path rel(name);
    if (rel.empty() || rel.is_absolute())
        throw std::runtime_error("PNG must be relative");
    for (const auto &part : rel)
        if (part == "..")
            throw std::runtime_error("PNG cannot contain ..");
    auto file = std::filesystem::canonical(root / rel), base = std::filesystem::canonical(root);
    auto local = file.lexically_relative(base);
    if (local.empty() || *local.begin() == ".." || file.extension() != ".png")
        throw std::runtime_error("PNG outside component package");
    unsigned char b[24]{};
    std::ifstream in(file, std::ios::binary);
    in.read(reinterpret_cast<char *>(b), 24);
    const unsigned char signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (in.gcount() != 24 || !std::equal(signature, signature + 8, b) || b[12] != 'I' ||
        b[13] != 'H' || b[14] != 'D' || b[15] != 'R')
        throw std::runtime_error("invalid PNG header: " + file.string());
    auto number = [&](int i) {
        return (uint32_t(b[i]) << 24) | (uint32_t(b[i + 1]) << 16) | (uint32_t(b[i + 2]) << 8) |
               b[i + 3];
    };
    auto w = number(16), h = number(20);
    if (!w || !h || w > 4096 || h > 4096)
        throw std::runtime_error("PNG size outside 1..4096");
    return {static_cast<int>(w), static_cast<int>(h)};
}

Json expand_components(const Json &source, const std::filesystem::path &path, Layout *tree) {
    only(source, {"$schema", "profile", "width", "height", "background-color", "background-image",
                  "images", "components", "texts", "containers"});
    auto profile = source.at("profile").get<std::string>();
    if (profile.empty())
        throw std::runtime_error("layout profile must not be empty");
    Json expanded = {{"canvas", Json::object()}, {"elements", Json::array()}};
    for (const auto *key : {"width", "height", "background-color", "background-image"})
        if (source.contains(key))
            expanded["canvas"][key] = source.at(key);
    auto coordinate = [](const Json &j, const char *key, int maximum) {
        if (!j.contains(key))
            return 0;
        const auto &v = j.at(key);
        if (!v.is_number_integer() || v.get<int64_t>() < 0 || v.get<int64_t>() > maximum)
            throw std::runtime_error(std::string(key) + " outside screen coordinate range");
        return v.get<int>();
    };
    auto list = [](const Json &j, const char *key) {
        auto result = j.value(key, Json::array());
        if (!result.is_array() || result.size() > 256)
            throw std::runtime_error(std::string(key) + " must be an array of at most 256 entries");
        return result;
    };
    Json catalog;
    if (std::filesystem::exists(path.parent_path() / "components.json")) {
        catalog = read(path.parent_path() / "components.json");
        if (catalog.at("version") != 1 || !catalog.at("components").is_object())
            throw std::runtime_error("invalid component catalog");
        if (catalog.contains("profile") && catalog.at("profile") != profile)
            throw std::runtime_error("layout and catalog profile mismatch");
        for (const auto &definition : catalog.at("components"))
            if (definition.value("type", std::string()) == "text" &&
                definition.value("text", std::string()).find('{') == std::string::npos)
                throw std::runtime_error("fixed text belongs in layout texts");
    }
    unsigned image_index = 0, text_index = 0;
    auto append_texts = [&](const Json &entries, int parent_x, int parent_y) {
        for (const auto &entry : entries) {
            only(entry, {"name", "text", "x", "y", "color", "visible"});
            editor_name(entry);
            auto text = entry.at("text").get<std::string>();
            if (text.find_first_of("{}") != std::string::npos)
                throw std::runtime_error(
                    "layout texts must be fixed; use components for dynamic text");
            Json e = {{"id", "__text_" + std::to_string(text_index++)},
                      {"type", "text"},
                      {"text", entry.at("text")},
                      {"color", entry.value("color", std::string("#FFFFFF"))},
                      {"visible", entry.value("visible", std::string("always"))},
                      {"scale", 1},
                      {"x", parent_x + coordinate(entry, "x", ScreenWidth - 1)},
                      {"y", parent_y + coordinate(entry, "y", ScreenHeight - 1)}};
            expanded["elements"].push_back(std::move(e));
            if (expanded["elements"].size() > 256)
                throw std::runtime_error("layout exceeds 256 elements");
        }
    };
    auto append = [&](const Json &instances, int parent_x, int parent_y,
                      std::vector<Component> &placements, bool decorative) {
        for (const auto &instance : instances) {
            if (decorative) {
                only(instance, {"name", "image", "x", "y", "align"});
                editor_name(instance);
                if (!instance.contains("image"))
                    throw std::runtime_error("image entry requires image");
            } else {
                only(instance, {"name", "x", "y"});
                if (!instance.contains("name"))
                    throw std::runtime_error("component entry requires name");
            }
            Component placement;
            placement.x = coordinate(instance, "x", ScreenWidth - 1);
            placement.y = coordinate(instance, "y", ScreenHeight - 1);
            Json e;
            std::string id;
            if (decorative) {
                placement.image = instance.at("image").get<std::string>();
                id = "__image_" + std::to_string(image_index++);
                e = {{"type", "image"}, {"file", placement.image}, {"visible", "always"}};
            } else {
                placement.name = instance.at("name").get<std::string>();
                auto name = placement.name;
                if (catalog.is_null()) {
                    catalog = read(path.parent_path() / "components.json");
                    if (catalog.at("version") != 1 || !catalog.at("components").is_object())
                        throw std::runtime_error("invalid component catalog");
                    if (catalog.contains("profile") && catalog.at("profile") != profile)
                        throw std::runtime_error("layout and catalog profile mismatch");
                }
                if (!catalog.at("components").contains(name))
                    throw std::runtime_error("unknown component: " + name);
                e = catalog.at("components").at(name);
                only(e, {"type", "description", "file", "empty_file", "text", "color", "field",
                         "maximum", "visible", "states", "when", "editor_hidden"});
                id = name;
                std::replace(id.begin(), id.end(), '.', '_');
            }
            e.erase("description");
            e.erase("editor_hidden");
            e["id"] = id;
            e["x"] = placement.x + parent_x;
            e["y"] = placement.y + parent_y;
            if (decorative && instance.contains("align")) {
                auto align = instance.at("align").get<std::string>();
                if (align != "horizontal" && align != "vertical" && align != "both")
                    throw std::runtime_error("image align must be horizontal, vertical or both");
                bool horizontal = align != "vertical", vertical = align != "horizontal";
                if ((horizontal && instance.contains("x")) || (vertical && instance.contains("y")))
                    throw std::runtime_error("image coordinate conflicts with alignment");
                auto size = png_dimensions(path.parent_path(), placement.image);
                auto width = source.at("width").get<int>(), height = source.at("height").get<int>();
                if (size.first > width || size.second > height)
                    throw std::runtime_error("aligned image exceeds canvas");
                if (horizontal)
                    e["x"] = (width - size.first) / 2;
                if (vertical)
                    e["y"] = (height - size.second) / 2;
            }
            auto type = e.at("type").get<std::string>();
            if (type == "text") {
                auto value = e.at("text").get<std::string>();
                if (value.find('{') == std::string::npos)
                    throw std::runtime_error("fixed text belongs in layout texts");
                e["scale"] = 1;
            } else {
                int width = 0, height = 0;
                if (type == "state_image") {
                    for (const auto &[value, file] : e.at("states").items()) {
                        auto size = png_dimensions(path.parent_path(), file.get<std::string>());
                        width = std::max(width, size.first);
                        height = std::max(height, size.second);
                    }
                } else {
                    auto size = png_dimensions(path.parent_path(), e.at("file").get<std::string>());
                    width = size.first;
                    height = size.second;
                    if (type == "image_bar" &&
                        png_dimensions(path.parent_path(), e.at("empty_file").get<std::string>()) !=
                            size)
                        throw std::runtime_error(
                            "bar PNGs must have identical native dimensions: " + placement.name);
                }
                e["width"] = width;
                e["height"] = height;
            }

            placements.push_back(placement);
            expanded["elements"].push_back(std::move(e));
            if (expanded["elements"].size() > 256)
                throw std::runtime_error("layout exceeds 256 components");
        }
    };
    Layout parsed;
    parsed.profile = profile;
    append(list(source, "images"), 0, 0, parsed.images, true);
    append(list(source, "components"), 0, 0, parsed.components, false);
    append_texts(list(source, "texts"), 0, 0);
    for (const auto &entry : list(source, "containers")) {
        only(entry, {"x", "y", "images", "components", "texts"});
        Container container;
        container.x = coordinate(entry, "x", ScreenWidth - 1);
        container.y = coordinate(entry, "y", ScreenHeight - 1);
        append(list(entry, "images"), container.x, container.y, container.images, true);
        append(list(entry, "components"), container.x, container.y, container.components, false);
        append_texts(list(entry, "texts"), container.x, container.y);
        parsed.containers.push_back(std::move(container));
    }
    if (tree) {
        tree->profile = std::move(parsed.profile);
        tree->images = std::move(parsed.images);
        tree->components = std::move(parsed.components);
        tree->containers = std::move(parsed.containers);
    }
    return expanded;
}
} // namespace companion
