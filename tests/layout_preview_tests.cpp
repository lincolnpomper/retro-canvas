#include "layout_preview.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using companion::Json;

namespace {
void check(bool condition, const std::string &message) {
    if (!condition)
        throw std::runtime_error(message);
}

const Json &find(const Json &elements, const std::string &id) {
    for (const auto &e : elements)
        if (e.at("id") == id)
            return e;
    throw std::runtime_error("missing element " + id);
}
} // namespace

int main() {
    const fs::path workspace = TEST_SOURCE_DIR;
    auto temp = fs::temp_directory_path() /
                ("retro-layout-preview-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        check(companion::preview::component_label("ammo.missile.bar", "ammo / missile / bar") ==
                  "Ammo missile bar",
              "label from description");
        check(companion::preview::component_label("time.value", "") == "Time value",
              "label from name");

        for (const auto &path : fs::recursive_directory_iterator(workspace / "profile")) {
            if (path.path().filename() != "components.json")
                continue;
            Json definitions;
            {
                std::ifstream in(path.path());
                in >> definitions;
            }
            const auto &components = definitions.at("components");
            check(!components.contains("session.status") && !components.contains("session.message"),
                  "session diagnostics must not be canvas components: " + path.path().string());
        }

        auto layout_file = workspace / "profile/gba/metroid-fusion/layout.json";
        Json raw;
        {
            std::ifstream in(layout_file);
            in >> raw;
        }
        auto preview = companion::preview::build(workspace, layout_file);
        check(preview.at("version") == 1 && preview.at("profile") == "gba-metroid-fusion",
              "header");
        check(preview.at("canvas").at("width") == 320 && preview.at("canvas").at("x") == 0,
              "canvas size");
        check(preview.at("canvas").at("background_color") == "#090E16FF", "background color");
        check(fs::is_regular_file(preview.at("font").at("file").get<std::string>()), "font file");
        const auto &elements = preview.at("elements");
        check(elements.size() == raw.value("images", Json::array()).size() +
                                     raw.at("components").size() + raw.at("texts").size(),
              "one element per layout entry");

        const auto &bar = find(elements, "energy_bar");
        check(bar.at("type") == "image_bar" && bar.at("visible") == true, "energy bar visible");
        check(bar.at("source") ==
                  Json{{"list", "components"}, {"index", 1}, {"container", nullptr}},
              "bar source");
        check(bar.at("fill_width").get<int>() >= 0 && bar.at("fill_width") <= bar.at("width"),
              "bar fill range");
        check(fs::is_regular_file(bar.at("file").get<std::string>()) &&
                  fs::is_regular_file(bar.at("empty_file").get<std::string>()),
              "bar files");

        const auto &title = find(elements, "__text_0");
        check(title.at("text") == "Metroid Fusion" && title.at("color") == "#41DCE6FF",
              "fixed text");
        check(find(elements, "energy_value").at("text").get<std::string>().find(" / ") !=
                  std::string::npos,
              "dynamic text formatted with sample data");

        bool listed = false;
        for (const auto &entry : preview.at("catalog"))
            if (entry.at("name") == "energy.bar")
                listed = entry.at("label") == "Energy bar" && entry.at("type") == "image_bar";
        check(listed, "catalog entry");

        // Mario's editor offers one automatic reserve item, while legacy names
        // remain valid in existing layouts. Exercise every mapped sample state.
        fs::create_directories(temp);
        const auto mario_layout = workspace / "profile/snes/super-mario-world/layout.json";
        Json mario_sample;
        {
            std::ifstream in(workspace / "workshop/sample-data/snes/snes-super-mario-world.json");
            in >> mario_sample;
        }
        const char *files[] = {"", "reserve-item-mushroom.png", "reserve-item-flower.png",
                               "reserve-item-star.png", "reserve-item-feather.png"};
        for (int value = 0; value <= 4; ++value) {
            mario_sample["values"]["item_box"] = value;
            const auto sample_file = temp / "mario-sample.json";
            {
                std::ofstream out(sample_file);
                out << mario_sample.dump();
            }
            auto mario = companion::preview::build(workspace, mario_layout, sample_file);
            const auto &item = find(mario.at("elements"), "reserve_item");
            check(item.at("visible") == (value != 0), "reserve item visibility");
            if (value)
                check(fs::path(item.at("file").get<std::string>()).filename() == files[value],
                      "reserve item image");
            bool automatic = false;
            for (const auto &entry : mario.at("catalog")) {
                auto name = entry.at("name").get<std::string>();
                if (name == "reserve.item")
                    automatic = true;
                check(name != "session.status" && name != "session.message" &&
                          name != "player.powerup.value" && name != "reserve.value" &&
                          name.rfind("reserve.item.", 0) != 0,
                      "internal and legacy values absent from picker");
            }
            check(automatic, "automatic reserve item offered");
        }
        auto legacy = temp / "legacy.json";
        Json legacy_layout = {{"profile", "snes-super-mario-world"},
                              {"width", 320},
                              {"height", 240},
                              {"components", {{{"name", "reserve.item.feather"}}}}};
        {
            std::ofstream out(legacy);
            out << legacy_layout.dump();
        }
        auto legacy_preview = companion::preview::build(workspace, legacy);
        check(find(legacy_preview.at("elements"), "reserve_item_feather").at("visible") == true,
              "legacy component renders");

        // An unsaved layout outside the package resolves assets through the profile index.
        auto draft = temp / "draft.json";
        Json edited = {
            {"profile", "gba-metroid-fusion"},
            {"width", 320},
            {"height", 240},
            {"components", {{{"name", "energy.bar"}, {"x", 20}, {"y", 30}}}},
            {"containers", {{{"x", 10}, {"y", 100}, {"texts", {{{"text", "HELLO"}, {"x", 2}}}}}}}};
        {
            std::ofstream out(draft);
            out << edited.dump();
        }
        auto moved = companion::preview::build(workspace, draft).at("elements");
        check(moved.size() == 2, "draft element count");
        check(find(moved, "energy_bar").at("x") == 20 && find(moved, "energy_bar").at("y") == 30,
              "draft position");
        const auto &nested = find(moved, "__text_0");
        check(nested.at("x") == 12 && nested.at("y") == 100, "container offset");
        check(nested.at("source") == Json{{"list", "texts"}, {"index", 0}, {"container", 0}},
              "container source");

        edited["containers"][0]["texts"][0]["name"] = "textGreeting";
        edited["images"] = Json::array(
            {{{"name", "imageBar"}, {"image", "images/components/energy-bar-full.png"}}});
        {
            std::ofstream out(draft);
            out << edited.dump();
        }
        auto named = companion::preview::build(workspace, draft).at("elements");
        check(find(named, "__text_0") == nested,
              "editor names do not affect text rendering or source locators");
        check(find(named, "__image_0").at("type") == "image", "named decorative images render");
        for (const Json &bad :
             {Json(""), Json("Name"), Json("bad name"), Json(42), Json(std::string(49, 'a'))}) {
            edited["containers"][0]["texts"][0]["name"] = bad;
            {
                std::ofstream out(draft);
                out << edited.dump();
            }
            bool invalid = false;
            try {
                companion::preview::build(workspace, draft);
            } catch (const std::exception &) {
                invalid = true;
            }
            check(invalid, "invalid text editor name rejected");
        }
        edited["containers"][0]["texts"][0]["name"] = "textGreeting";
        edited["images"][0]["name"] = "invalid image name";
        {
            std::ofstream out(draft);
            out << edited.dump();
        }
        bool invalid_image = false;
        try {
            companion::preview::build(workspace, draft);
        } catch (const std::exception &) {
            invalid_image = true;
        }
        check(invalid_image, "invalid image editor name rejected");
        edited.erase("images");

        edited["components"] = Json::array({{{"name", "missing.component"}}});
        {
            std::ofstream out(draft);
            out << edited.dump();
        }
        bool rejected = false;
        try {
            companion::preview::build(workspace, draft);
        } catch (const std::exception &) {
            rejected = true;
        }
        check(rejected, "unknown component rejected");
        fs::remove_all(temp);
        std::cout << "layout preview tests passed\n";
        return 0;
    } catch (const std::exception &error) {
        fs::remove_all(temp);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
