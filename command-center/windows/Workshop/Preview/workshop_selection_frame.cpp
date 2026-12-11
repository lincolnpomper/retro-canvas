#include "workshop_preview.hpp"
#include <algorithm>

namespace retro_canvas::windows::workshop {
std::optional<PreviewRect> selectionFrame(const nlohmann::json &document,
                                          const companion::workshop::editor::ItemSource &source) {
    using companion::workshop::editor::ItemList;
    const char *list = source.list == ItemList::components ? "components"
                       : source.list == ItemList::texts    ? "texts"
                                                           : "images";
    std::optional<PreviewRect> result;
    const auto &canvas = document.at("canvas");
    const auto &font = document.at("font");
    for (const auto &element : document.at("elements")) {
        if (!element.at("visible").get<bool>())
            continue;
        const auto &origin = element.at("source");
        if (origin.at("list") != list || origin.at("index") != source.index)
            continue;
        if (source.container ? (!origin.at("container").is_number_integer() ||
                                origin.at("container").get<int64_t>() < 0 ||
                                origin.at("container").get<size_t>() != *source.container)
                             : !origin.at("container").is_null())
            continue;
        int width = 0, height = 0;
        if (element.at("type") == "text") {
            auto text = element.value("text", std::string{});
            size_t count = 0;
            for (unsigned char c : text)
                if ((c & 0xc0) != 0x80)
                    ++count;
            int scale = element.value("scale", 1);
            width = int(count) * font.at("cell_width").get<int>() * scale;
            height = font.at("glyph_height").get<int>() * scale;
        } else if (element.contains("width") && element.contains("height") &&
                   element["width"].is_number_integer() && element["height"].is_number_integer()) {
            width = element["width"].get<int>();
            height = element["height"].get<int>();
        }
        if (width <= 0 || height <= 0)
            continue;
        PreviewRect box{canvas.at("x").get<int>() + element.at("x").get<int>(),
                        canvas.at("y").get<int>() + element.at("y").get<int>(), width, height};
        if (!result)
            result = box;
        else {
            int right = std::max(result->x + result->width, box.x + box.width),
                bottom = std::max(result->y + result->height, box.y + box.height);
            result->x = std::min(result->x, box.x);
            result->y = std::min(result->y, box.y);
            result->width = right - result->x;
            result->height = bottom - result->y;
        }
    }
    return result;
}
} // namespace retro_canvas::windows::workshop
