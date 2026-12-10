#include "layout_preview.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
namespace fs = std::filesystem;
using companion::Json;

namespace companion::preview {
namespace {
std::string hex(const companion::Color &c) {
    char buffer[10];
    std::snprintf(buffer, sizeof buffer, "#%02X%02X%02X%02X", c[0], c[1], c[2], c[3]);
    return buffer;
}

Json list(const Json &owner, const char *key) {
    return owner.contains(key) ? owner.at(key) : Json::array();
}
} // namespace

std::string component_label(const std::string &name, const std::string &description) {
    std::string source = description.empty() ? name : description, label;
    for (char ch : source) {
        bool separator = ch == '/' || ch == '.' || ch == '_' || ch == ' ';
        if (separator) {
            if (!label.empty() && label.back() != ' ')
                label += ' ';
        } else
            label += ch;
    }
    while (!label.empty() && label.back() == ' ')
        label.pop_back();
    if (!label.empty())
        label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
    return label;
}

Json build(const fs::path &workspace, const fs::path &path, const fs::path &sample_file) {
    const auto assets = workspace / "profile";
    auto layout = companion::load_layout(path, assets);
    auto data = sample_file.empty()
                    ? companion::sample_data_path(
                          companion::workspace_sample_data_directory(workspace), layout.profile)
                    : sample_file;
    companion::validate_sample_data(layout, data);
    auto sample = companion::load_sample_data(data);
    if (sample.profile != layout.profile)
        throw std::runtime_error("sample data profile does not match layout");

    Json raw;
    {
        std::ifstream in(path);
        in >> raw;
    }
    // Each layout entry yields exactly one element, in this order (see expand_components).
    std::vector<Json> sources;
    auto collect = [&](const Json &owner, const Json &container) {
        for (const char *key : {"images", "components", "texts"}) {
            auto entries = list(owner, key);
            for (size_t index = 0; index < entries.size(); ++index)
                sources.push_back({{"list", key}, {"index", index}, {"container", container}});
        }
    };
    collect(raw, nullptr);
    auto containers = list(raw, "containers");
    for (size_t index = 0; index < containers.size(); ++index)
        collect(containers.at(index), index);
    if (sources.size() != layout.elements.size())
        throw std::runtime_error("layout entries do not match elements");

    Json catalog = Json::array();
    auto catalog_file = layout.asset_directory / "components.json";
    if (fs::exists(catalog_file)) {
        Json definitions;
        {
            std::ifstream in(catalog_file);
            in >> definitions;
        }
        for (const auto &[name, definition] : definitions.at("components").items()) {
            if (definition.value("editor_hidden", false))
                continue;
            catalog.push_back(
                {{"name", name},
                 {"type", definition.at("type")},
                 {"label", component_label(name, definition.value("description", std::string()))}});
        }
    }

    const int origin_x = (companion::ScreenWidth - layout.width) / 2,
              origin_y = (companion::ScreenHeight - layout.height) / 2;
    Json canvas = {{"width", layout.width},
                   {"height", layout.height},
                   {"x", origin_x},
                   {"y", origin_y},
                   {"background_color", hex(layout.background)},
                   {"background_image", layout.background_image.empty()
                                            ? Json()
                                            : Json(layout.background_image.u8string())}};

    Json elements = Json::array();
    for (size_t index = 0; index < layout.elements.size(); ++index) {
        const auto &e = layout.elements[index];
        bool shown = companion::visible(e, sample);
        Json out = {{"id", e.id}, {"type", e.type},   {"x", e.x},
                    {"y", e.y},   {"visible", shown}, {"source", sources[index]}};
        if (e.type == "text") {
            out["text"] = shown ? companion::format_text(e.text, sample) : std::string();
            out["color"] = hex(e.color);
            out["scale"] = e.scale;
        } else {
            out["width"] = e.width;
            out["height"] = e.height;
        }
        if (e.type == "image")
            out["file"] = e.image.u8string();
        if (e.type == "image_bar") {
            out["file"] = e.image.u8string();
            out["empty_file"] = e.empty_image.u8string();
            out["tile_width"] = e.tile_width ? e.tile_width : e.width;
            int filled = 0;
            if (shown) {
                auto maximum = sample.values.at(e.maximum), current = sample.values.at(e.field);
                double fraction =
                    maximum > 0 ? static_cast<double>(current) / static_cast<double>(maximum) : 0;
                filled = static_cast<int>(e.width * std::clamp(fraction, 0.0, 1.0));
            }
            out["fill_width"] = filled;
        }
        if (e.type == "state_image") {
            if (shown) {
                const auto &file = e.states.at(sample.values.at(e.field));
                auto size =
                    companion::png_dimensions(file.parent_path(), file.filename().u8string());
                out["file"] = file.u8string();
                out["width"] = size.first;
                out["height"] = size.second;
            } else
                out["file"] = nullptr;
        }
        elements.push_back(std::move(out));
    }
    return {{"version", 1},
            {"profile", layout.profile},
            {"layout_file", layout.path.u8string()},
            {"sample_data_file", fs::absolute(data).u8string()},
            {"screen", {{"width", companion::ScreenWidth}, {"height", companion::ScreenHeight}}},
            {"canvas", canvas},
            {"font",
             {{"file", (assets / "shared/font.png").u8string()},
              {"alphabet", companion::FontAlphabet},
              {"cell_width", 4},
              {"glyph_width", 3},
              {"glyph_height", 5}}},
            {"catalog", catalog},
            {"elements", elements}};
}
} // namespace companion::preview
