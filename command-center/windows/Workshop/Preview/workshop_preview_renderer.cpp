#include "workshop_preview.hpp"
#include <stb/stb_image.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>

namespace retro_canvas::windows::workshop {
namespace {
using Json = nlohmann::json;

struct Rect {
    int x, y, w, h;
};

struct Image {
    int w, h;
    std::vector<uint8_t> pixels;
};

Rect intersect(Rect a, Rect b) {
    int x = std::max(a.x, b.x), y = std::max(a.y, b.y);
    int r = std::min(a.x + a.w, b.x + b.w), bottom = std::min(a.y + a.h, b.y + b.h);
    return {x, y, std::max(0, r - x), std::max(0, bottom - y)};
}

struct Color {
    int r, g, b, a;
};

Color color(const std::string &value) {
    auto s = value;
    if (!s.empty() && s[0] == '#')
        s.erase(0, 1);
    if (s.size() != 6 && s.size() != 8)
        throw std::runtime_error("Invalid preview color");
    size_t used = 0;
    unsigned long v = std::stoul(s, &used, 16);
    if (used != s.size())
        throw std::runtime_error("Invalid preview color");
    if (s.size() == 6)
        v = (v << 8) | 255;
    return {int((v >> 24) & 255), int((v >> 16) & 255), int((v >> 8) & 255), int(v & 255)};
}

class Raster {
    int w_, h_;
    std::vector<uint8_t> pixels_;
    Rect clip_;
    std::map<std::string, Image> images_;

  public:
    Raster(int w, int h) : w_(w), h_(h), pixels_(size_t(w) * h * 4, 255), clip_{0, 0, w, h} {
        for (size_t i = 0; i < pixels_.size(); i += 4)
            pixels_[i] = pixels_[i + 1] = pixels_[i + 2] = 0;
    }

    void clip(Rect r) {
        clip_ = intersect(r, {0, 0, w_, h_});
    }

    void blend(int x, int y, int r, int g, int b, int alpha) {
        auto i = (size_t(y) * w_ + x) * 4;
        int keep = 255 - alpha;
        pixels_[i] = uint8_t(std::min(255, r + pixels_[i] * keep / 255));
        pixels_[i + 1] = uint8_t(std::min(255, g + pixels_[i + 1] * keep / 255));
        pixels_[i + 2] = uint8_t(std::min(255, b + pixels_[i + 2] * keep / 255));
    }

    void fill(Rect r, Color c) {
        auto a = intersect(clip_, r);
        for (int y = a.y; y < a.y + a.h; ++y)
            for (int x = a.x; x < a.x + a.w; ++x)
                blend(x, y, c.r * c.a / 255, c.g * c.a / 255, c.b * c.a / 255, c.a);
    }

    const Image &image(const std::string &path) {
        auto found = images_.find(path);
        if (found != images_.end())
            return found->second;
        std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), {});
        if (data.empty() || data.size() > 64 * 1024 * 1024)
            throw std::runtime_error("Could not read preview image: " + path);
        int w = 0, h = 0, n = 0;
        auto p = stbi_load_from_memory(data.data(), int(data.size()), &w, &h, &n, 4);
        if (!p)
            throw std::runtime_error("Could not decode preview image: " + path);
        Image image{w, h, {}};
        image.pixels.assign(p, p + size_t(w) * h * 4);
        stbi_image_free(p);
        return images_.emplace(path, std::move(image)).first->second;
    }

    void draw(const Image &image, Rect src, Rect dst, Color tint = {255, 255, 255, 255}) {
        if (src.w <= 0 || src.h <= 0 || dst.w <= 0 || dst.h <= 0)
            return;
        auto a = intersect(clip_, dst);
        for (int y = a.y; y < a.y + a.h; ++y)
            for (int x = a.x; x < a.x + a.w; ++x) {
                int sx = src.x + ((x - dst.x) * 2 + 1) * src.w / (2 * dst.w),
                    sy = src.y + ((y - dst.y) * 2 + 1) * src.h / (2 * dst.h);
                if (sx < 0 || sy < 0 || sx >= image.w || sy >= image.h)
                    continue;
                auto i = (size_t(sy) * image.w + sx) * 4;
                int alpha = image.pixels[i + 3] * tint.a / 255;
                blend(x, y,
                      image.pixels[i] * image.pixels[i + 3] / 255 * tint.r / 255 * tint.a / 255,
                      image.pixels[i + 1] * image.pixels[i + 3] / 255 * tint.g / 255 * tint.a / 255,
                      image.pixels[i + 2] * image.pixels[i + 3] / 255 * tint.b / 255 * tint.a / 255,
                      alpha);
            }
    }

    std::vector<uint8_t> bmp() const {
        const uint32_t size = 54 + uint32_t(pixels_.size());
        std::vector<uint8_t> out(size, 0);
        auto put = [&](int at, uint32_t v) {
            for (int i = 0; i < 4; ++i)
                out[at + i] = uint8_t(v >> (8 * i));
        };
        out[0] = 'B';
        out[1] = 'M';
        put(2, size);
        put(10, 54);
        put(14, 40);
        put(18, w_);
        put(22, uint32_t(-h_));
        out[26] = 1;
        out[28] = 32;
        put(34, uint32_t(pixels_.size()));
        for (size_t i = 0; i < pixels_.size(); i += 4) {
            out[54 + i] = pixels_[i + 2];
            out[55 + i] = pixels_[i + 1];
            out[56 + i] = pixels_[i];
            out[57 + i] = 255;
        }
        return out;
    }
};
} // namespace

std::vector<uint8_t> renderPreviewBitmap(const Json &doc) {
    if (doc.at("version") != 1)
        throw std::runtime_error("Unsupported preview version");
    const auto &screen = doc.at("screen");
    int w = screen.at("width"), h = screen.at("height");
    if (w < 1 || h < 1 || w > 4096 || h > 4096)
        throw std::runtime_error("Invalid preview dimensions");
    Raster raster(w, h);
    const auto &c = doc.at("canvas");
    Rect canvas{c.at("x"), c.at("y"), c.at("width"), c.at("height")};
    raster.clip(canvas);
    raster.fill(canvas, color(c.at("background_color")));
    if (c.contains("background_image") && c["background_image"].is_string()) {
        const auto &img = raster.image(c["background_image"]);
        raster.draw(img, {0, 0, img.w, img.h}, canvas);
    }
    const auto &font = doc.at("font");
    for (const auto &e : doc.at("elements")) {
        if (!e.at("visible").get<bool>())
            continue;
        auto type = e.at("type").get<std::string>();
        int x = canvas.x + e.at("x").get<int>(), y = canvas.y + e.at("y").get<int>();
        if (type == "text") {
            auto text = e.value("text", std::string{});
            if (text.empty())
                continue;
            const auto &img = raster.image(font.at("file"));
            auto alphabet = font.at("alphabet").get<std::string>();
            int scale = std::max(1, e.value("scale", 1)), cell = font.at("cell_width"),
                gw = font.at("glyph_width"), gh = font.at("glyph_height");
            auto tint = color(e.value("color", std::string("#FFFFFFFF")));
            for (size_t pos = 0; pos < text.size();) {
                unsigned char ch = static_cast<unsigned char>(text[pos++]);
                // The bitmap font is ASCII; skip the remaining UTF-8 bytes as
                // one unsupported character instead of advancing per byte.
                if (ch >= 0x80)
                    while (pos < text.size() &&
                           (static_cast<unsigned char>(text[pos]) & 0xc0) == 0x80)
                        ++pos;
                if (x + gw * scale > canvas.x + canvas.w)
                    break;
                auto index = ch < 0x80 ? alphabet.find(char(std::toupper(ch))) : std::string::npos;
                if (index != std::string::npos)
                    raster.draw(img, {int(index) * cell, 0, gw, gh}, {x, y, gw * scale, gh * scale},
                                tint);
                x += cell * scale;
            }
        } else if (type == "image" || type == "state_image") {
            if (!e.contains("file") || !e["file"].is_string())
                continue;
            const auto &img = raster.image(e["file"]);
            raster.draw(img, {0, 0, img.w, img.h}, {x, y, e.at("width"), e.at("height")});
        } else if (type == "image_bar") {
            int width = e.at("width"), height = e.at("height"),
                step = std::max(1, e.value("tile_width", width));
            for (int layer = 0; layer < 2; ++layer) {
                int visible = layer ? std::clamp(e.value("fill_width", 0), 0, width) : width;
                if (!visible)
                    continue;
                const auto &img = raster.image(e.at(layer ? "file" : "empty_file"));
                raster.clip(intersect(canvas, {x, y, visible, height}));
                for (int offset = 0; offset < width; offset += step)
                    raster.draw(img, {0, 0, img.w, img.h}, {x + offset, y, step, height});
            }
            raster.clip(canvas);
        } else
            throw std::runtime_error("Unsupported preview element: " + type);
    }
    return raster.bmp();
}
} // namespace retro_canvas::windows::workshop
