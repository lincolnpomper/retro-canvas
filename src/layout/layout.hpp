#pragma once
#include "companion.hpp"
#include <array>
#include <set>

namespace companion {
using Color = std::array<uint8_t, 4>;
// Fixed logical device display; the canvas is a centered region inside it.
inline constexpr int ScreenWidth = 320, ScreenHeight = 240;
// Glyph order in shared/font.png: 3x5 glyphs in 4-pixel cells.
inline constexpr char FontAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 /:,-";

struct Component {
    std::string name;
    std::string image;
    int x = 0, y = 0;
};

struct Container {
    int x = 0, y = 0;
    std::vector<Component> images, components;
};

struct Element {
    std::string id, type, visibility, text, field, maximum;
    int x = 0, y = 0, width = 0, height = 0, scale = 1, tile_width = 0;
    Color color{255, 255, 255, 255}, track{30, 42, 57, 255};
    std::filesystem::path image, empty_image;
    std::map<int64_t, std::filesystem::path> states;
    std::string condition_field;
    int64_t condition_value = 0;
};

struct Layout {
    std::string profile;
    std::vector<Component> images, components;
    std::vector<Container> containers;
    std::filesystem::path path, asset_directory;
    int width = ScreenWidth, height = ScreenHeight;
    bool native_pixels = false;
    Color background{0, 0, 0, 255};
    std::filesystem::path background_image;
    std::vector<Element> elements;
};

Json expand_components(const Json &, const std::filesystem::path &, Layout * = nullptr);
std::pair<int, int> png_dimensions(const std::filesystem::path &, const std::string &);
Layout load_layout(const std::filesystem::path &, const std::filesystem::path &assets = {});
std::filesystem::path workspace_sample_data_directory(const std::filesystem::path &workspace);
std::filesystem::path sample_data_path(const std::filesystem::path &, const std::string &);
std::filesystem::path resolve_layout(const std::filesystem::path &assets,
                                     const std::string &profile = "");
Sample load_sample_data(const std::filesystem::path &);
void validate_sample_data(const Layout &, const std::filesystem::path &);
bool visible(const Element &, const Sample &);
std::string format_text(const std::string &, const Sample &);
} // namespace companion
