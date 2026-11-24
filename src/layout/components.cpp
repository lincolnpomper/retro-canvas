#include "layout.hpp"
#include <fstream>
#include <algorithm>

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
                  "images", "components", "containers"});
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
    unsigned image_index = 0;
    auto append = [&](const Json &instances, int parent_x, int parent_y,
                      std::vector<Component> &placements, bool decorative) {
        for (const auto &instance : instances) {
            if (decorative) {
                only(instance, {"image", "x", "y"});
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
                         "maximum", "visible", "states", "when"});
                id = name;
                std::replace(id.begin(), id.end(), '.', '_');
            }
            e.erase("description");
            e["id"] = id;
            e["x"] = placement.x + parent_x;
            e["y"] = placement.y + parent_y;
            auto type = e.at("type").get<std::string>();
            if (type == "text")
                e["scale"] = 1;
            else {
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
    for (const auto &entry : list(source, "containers")) {
        only(entry, {"x", "y", "images", "components"});
        Container container;
        container.x = coordinate(entry, "x", ScreenWidth - 1);
        container.y = coordinate(entry, "y", ScreenHeight - 1);
        append(list(entry, "images"), container.x, container.y, container.images, true);
        append(list(entry, "components"), container.x, container.y, container.components, false);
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
