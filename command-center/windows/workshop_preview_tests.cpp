#include "Workshop/Preview/workshop_preview.hpp"
#include "Workshop/Preview/workshop_preview_scale.hpp"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <stdexcept>
#include <iostream>
using namespace retro_canvas::windows::workshop;
using nlohmann::json;

int main(int argc, char **argv) {
    try {
        if (previewScale(0) != 1 || previewScale(319) != 1 || previewScale(320) != 1 ||
            previewScale(639) != 1 || previewScale(640) != 2 || previewScale(960) != 3)
            throw std::runtime_error("Preview integer scaling incorrect");
        auto path =
            std::filesystem::temp_directory_path() /
            ("retro-canvas-preview-test-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".png");
        unsigned char red[] = {255, 0, 0, 128};
        if (!stbi_write_png(path.string().c_str(), 1, 1, 4, red, 4))
            throw std::runtime_error("fixture write failed");
        auto file = path.u8string();
        std::string filename(file.begin(), file.end());
        json doc = {{"version", 1},
                    {"screen", {{"width", 4}, {"height", 3}}},
                    {"canvas",
                     {{"x", 1},
                      {"y", 1},
                      {"width", 2},
                      {"height", 2},
                      {"background_color", "#123456FF"},
                      {"background_image", nullptr}}},
                    {"font", json::object()},
                    {"elements", json::array({{{"type", "image"},
                                               {"visible", true},
                                               {"x", 0},
                                               {"y", 0},
                                               {"width", 1},
                                               {"height", 1},
                                               {"file", filename}},
                                              {{"type", "image"},
                                               {"visible", false},
                                               {"x", 1},
                                               {"y", 1},
                                               {"width", 1},
                                               {"height", 1},
                                               {"file", filename}}})}};
        auto bmp = renderPreviewBitmap(doc);
        std::filesystem::remove(path);
        auto pixel = [&](int x, int y, int channel) {
            return bmp.at(54 + (y * 4 + x) * 4 + channel);
        };
        if (bmp.size() != 102 || pixel(0, 0, 0) != 0 || pixel(1, 1, 2) != 136 ||
            pixel(1, 1, 1) != 25 || pixel(1, 1, 0) != 42 || pixel(2, 2, 2) != 0x12 ||
            pixel(2, 2, 1) != 0x34 || pixel(2, 2, 0) != 0x56)
            throw std::runtime_error("preview pixels, alpha, clipping or visibility incorrect");
        doc["version"] = 2;
        bool rejected = false;
        try {
            renderPreviewBitmap(doc);
        } catch (...) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("unsupported version accepted");
        using namespace companion::workshop::editor;
        json frames = {
            {"canvas", {{"x", 10}, {"y", 20}}},
            {"font", {{"cell_width", 4}, {"glyph_height", 5}}},
            {"elements",
             json::array({{{"visible", true},
                           {"type", "text"},
                           {"x", 3},
                           {"y", 4},
                           {"text", "Hi"},
                           {"scale", 2},
                           {"source", {{"list", "texts"}, {"index", 0}, {"container", nullptr}}}},
                          {{"visible", false},
                           {"type", "image"},
                           {"x", 1},
                           {"y", 2},
                           {"width", 8},
                           {"height", 9},
                           {"source", {{"list", "images"}, {"index", 0}, {"container", 1}}}}})}};
        auto frame = selectionFrame(frames, {ItemList::texts, 0, {}});
        if (!frame || frame->x != 13 || frame->y != 24 || frame->width != 16 || frame->height != 10)
            throw std::runtime_error("text selection frame incorrect");
        if (selectionFrame(frames, {ItemList::images, 0, 1}))
            throw std::runtime_error("hidden item must not be highlighted");
        frames["elements"][1]["visible"] = true;
        frame = selectionFrame(frames, {ItemList::images, 0, 1});
        if (!frame || frame->x != 11 || frame->y != 22 || frame->width != 8 || frame->height != 9)
            throw std::runtime_error("group selection frame incorrect");
        if (argc > 1) {
            std::ifstream input(argv[1], std::ios::binary);
            json actual;
            input >> actual;
            auto rendered = renderPreviewBitmap(actual);
            if (rendered.size() != 54 + 320 * 240 * 4)
                throw std::runtime_error("game preview dimensions incorrect");
        }
        if (argc > 3) {
            const auto workspace = std::filesystem::u8path(argv[3]);
            const auto layout = workspace / "profile/gba/metroid-fusion/layout.json";
            std::ifstream sourceFile(layout, std::ios::binary);
            std::string before((std::istreambuf_iterator<char>(sourceFile)), {});
            auto result = loadWorkshopPreview(std::filesystem::u8path(argv[2]), workspace, layout,
                                              L"gba-metroid-fusion");
            if (result.bitmap.size() != 54 + 320 * 240 * 4)
                throw std::runtime_error("preview process failed: " + result.error);
            auto draft = json::parse(before);
            draft["components"][0]["x"] = 111;
            auto changed = loadWorkshopPreview(std::filesystem::u8path(argv[2]), workspace, layout,
                                               L"gba-metroid-fusion", draft.dump());
            if (changed.bitmap.empty())
                throw std::runtime_error("draft preview failed: " + changed.error);
            bool found = false;
            for (const auto &element : changed.document.at("elements"))
                if (element.at("source").at("list") == "components" &&
                    element.at("source").at("index") == 0 &&
                    element.at("source").at("container").is_null())
                    found = element.at("x") == 111;
            if (!found)
                throw std::runtime_error("draft position missing from preview");
            std::ifstream afterFile(layout, std::ios::binary);
            std::string after((std::istreambuf_iterator<char>(afterFile)), {});
            if (after != before)
                throw std::runtime_error("draft preview modified original file");
        }
        std::cout << "Preview raster tests passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
