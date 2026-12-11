#include "layout_document.hpp"
#include "layout_items.hpp"
#include "layout_draft.hpp"
#include "../command-center/windows/Workshop/Editor/workshop_image_catalog.hpp"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace fs = std::filesystem;
using companion::workshop::editor::JsonValue;
using companion::workshop::editor::LayoutDocument;

static void check(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

int main() {
    try {
        const std::string source = "{\"b\":1,\"a\":[true,null,-0.5e2],\"s\":"
                                   "\"\\u00e9\\ud83d\\ude00\\n\",\"extra\":{\"value\":-0}}";
        auto document = LayoutDocument::parse(source);
        const auto &root = document.root();
        check(document.original_bytes() == source, "Original bytes changed");
        check(root.members.size() == 4 && root.members[0].first == "b" &&
                  root.members[1].first == "a" && root.members[3].first == "extra",
              "Object order changed");
        const auto *array = root.find("a");
        check(array && array->kind == JsonValue::Kind::array && array->items.size() == 3 &&
                  array->items[0].boolean && array->items[2].scalar == "-0.5e2",
              "Array or number literal changed");
        check(root.find("s") && root.find("s")->scalar == "\xc3\xa9\xf0\x9f\x98\x80\n",
              "Unicode or escapes changed");
        check(root.find("extra") && root.find("extra")->find("value") &&
                  root.find("extra")->find("value")->scalar == "-0",
              "Unknown value changed");
        check(LayoutDocument::parse("{\"n\":1e999999}").root().find("n")->scalar == "1e999999",
              "Large numeric literal changed");
        using namespace companion::workshop::editor;
        auto rewritten = LayoutDocument::parse(LayoutDraft(document).serialize());
        check(rewritten.root().members[0].first == "b" &&
                  rewritten.root().members[1].first == "a" &&
                  rewritten.root().find("extra")->find("value")->scalar == "-0",
              "Draft changed object order or unknown number");
        auto grouped = LayoutDocument::parse(
            R"({"components":[{"name":"energy.bar","x":14,"y":23}],"texts":[{"text":"Hello"},{"name":"named","text":"World"}],"images":[{"image":"icon.PNG","align":"horizontal"}],"containers":[{"components":[{"name":"ammo.value"}],"texts":[{"text":"Group"}],"images":[{"image":"item.png"}]}]})");
        auto components = layout_items(grouped, ItemList::components);
        auto texts = layout_items(grouped, ItemList::texts);
        auto images = layout_items(grouped, ItemList::images);
        check(components.size() == 2 && !components[0].source.container &&
                  components[1].source.container == 0 && components[1].source.index == 0,
              "Component source order incorrect");
        check(compact_component_name(components[0].name) == "energyBar",
              "Component display name incorrect");
        check(components[0].x == 14 && components[0].y == 23 && !images[0].edits_x &&
                  images[0].edits_y,
              "Position or alignment incorrect");
        check(texts.size() == 3 && texts[0].name == "text1" && texts[1].name == "named" &&
                  texts[2].name == "textGroup1Item1",
              "Text names incorrect");
        check(images.size() == 2 && images[0].name == "image1" && images[0].value == "icon" &&
                  images[1].name == "imageGroup1Item1",
              "Image names incorrect");
        LayoutDraft draft(grouped);
        check(draft.set_position({ItemList::images, 0, {}}, -5, 999), "Position edit failed");
        check(draft.set_text({ItemList::texts, 0, 0}, "Changed \"group\""),
              "Group text edit failed");
        check(draft.remove({ItemList::components, 0, 0}), "Group removal failed");
        auto updated = LayoutDocument::parse(draft.serialize());
        auto changedImages = layout_items(updated, ItemList::images);
        auto changedTexts = layout_items(updated, ItemList::texts);
        check(changedImages[0].x == 0 && changedImages[0].y == 239 && !changedImages[0].edits_x,
              "Position clamp or aligned axis incorrect");
        check(changedTexts[2].value == "Changed \"group\"" &&
                  layout_items(updated, ItemList::components).size() == 1,
              "Text or removal incorrect");
        check(layout_items(grouped, ItemList::components).size() == 2 &&
                  layout_items(grouped, ItemList::texts)[2].value == "Group",
              "Draft altered original");
        check(!draft.append(ItemList::components, "energy.bar"), "Duplicate component accepted");
        check(draft.append(ItemList::components, "ammo.value").has_value(),
              "Removed grouped component not available");
        auto newText = draft.append(ItemList::texts, "New");
        auto newImage = draft.append(ItemList::images, "new-icon");
        check(newText && newImage && draft.set_image(*newImage, "other.PNG"),
              "Could not add or edit items");
        check(!draft.set_image(*newImage, "../outside.png") &&
                  !draft.append(ItemList::images, "bad/../path"),
              "Unsafe image name accepted");
        check(draft.set_image(*newImage, "images/decorations/énergie icon.png"),
              "Valid decorative image filename rejected");
        check(draft.set_image(*newImage, "other.PNG"), "Could not restore image filename");
        check(draft.set_text(*newText, "{health} test"), "Text sanitization failed");
        check(draft.set_text({ItemList::texts, 0, 0}, std::string(1100, 'x')),
              "Long text edit failed");
        check(draft.move(*newText, 0), "Could not reorder root items");
        auto finalDraft = LayoutDocument::parse(draft.serialize());
        check(layout_items(finalDraft, ItemList::texts)[0].name == "text2" &&
                  layout_items(finalDraft, ItemList::texts)[0].value == "health test" &&
                  layout_items(finalDraft, ItemList::images)[1].value == "other",
              "Names, reorder, text or image extension incorrect");
        check(layout_items(finalDraft, ItemList::texts).back().value.size() == 1024,
              "Text length limit not enforced");
        auto ordered = LayoutDocument::parse(
            R"({"components":[{"name":"root.a"},{"name":"root.b"}],"containers":[{"components":[{"name":"group.a"},{"name":"group.b"},{"name":"group.c"}]}]})");
        LayoutDraft reordered(ordered);
        check(reordered.move({ItemList::components, 0, 0}, 2),
              "Could not move a grouped component down");
        check(reordered.move({ItemList::components, 1, {}}, 0),
              "Could not move a root component up");
        auto moved =
            layout_items(LayoutDocument::parse(reordered.serialize()), ItemList::components);
        check(moved[0].name == "root.b" && moved[1].name == "root.a" &&
                  moved[2].name == "group.b" && moved[4].name == "group.a",
              "Reordering changed the wrong group");
        check(!reordered.move({ItemList::components, 0, 0}, 3), "Out-of-range group move accepted");
        for (const auto &invalid :
             {std::string("{\"a\":1,}"), std::string("{\"a\":1,\"a\":2}"),
              std::string("{\"a\":[01]}"), std::string("{\"a\":\"\\x\"}"), std::string("{} {}"),
              std::string("{\"a\":\"\\ud83d\"}"), std::string("[]"),
              std::string("{\"s\":\"") + char(0xff) + "\"}"}) {
            bool rejected = false;
            try {
                (void)LayoutDocument::parse(invalid);
            } catch (const std::exception &) {
                rejected = true;
            }
            check(rejected, "Invalid document accepted");
        }
        std::string deep = "{\"a\":" + std::string(64, '[') + "0" + std::string(64, ']') + "}";
        bool rejected = false;
        try {
            (void)LayoutDocument::parse(deep);
        } catch (const std::exception &) {
            rejected = true;
        }
        check(rejected, "Excessive nesting accepted");
        const auto profileRoot = fs::path(TEST_SOURCE_DIR) / "profile";
        auto decorations = retro_canvas::windows::workshop::loadImageCatalog(
            fs::path(TEST_SOURCE_DIR), "snes-super-metroid",
            profileRoot / "snes/super-metroid/layout.json");
        check(std::find(decorations.begin(), decorations.end(), "images/decorations/border.png") !=
                  decorations.end(),
              "Super Metroid decorative image missing");
        std::ifstream indexFile(profileRoot / "index.json");
        auto index = nlohmann::json::parse(indexFile);
        check(!index.at("profiles").empty(), "No profile fixtures");
        for (const auto &item : index.at("profiles").items()) {
            const auto path = profileRoot / fs::u8path(item.value().get<std::string>());
            std::ifstream file(path, std::ios::binary);
            std::string before((std::istreambuf_iterator<char>(file)), {});
            check(!before.empty(), "Missing layout fixture");
            auto loaded = LayoutDocument::open(path);
            check(loaded.original_bytes() == before, "Opening changed layout bytes");
            std::ifstream afterFile(path, std::ios::binary);
            check(std::string((std::istreambuf_iterator<char>(afterFile)), {}) == before,
                  "Opening wrote to disk");
        }
        std::cout << "PASS: Workshop layout document reads without rewriting\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
