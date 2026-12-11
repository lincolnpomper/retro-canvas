#include "panel.hpp"
#include "game_scale.hpp"
#include <stb/stb_image.h>
#include <chrono>
#include <fstream>
#include <functional>
#include <iostream>
using namespace companion;

namespace {
int checks = 0;

void check(bool value, const std::string &message) {
    ++checks;
    if (!value)
        throw std::runtime_error(message);
}

void reject(const std::function<void()> &action) {
    bool rejected = false;
    try {
        action();
    } catch (const std::exception &) {
        rejected = true;
    }
    check(rejected, "invalid layout accepted");
}

void write(const std::filesystem::path &path, const Json &value) {
    std::ofstream(path) << value.dump(2);
}

Color pixel(const std::filesystem::path &path, int x, int y, bool canvas_coordinates = true) {
    int width = 0, height = 0, channels = 0;
    auto *pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
    if (!pixels)
        throw std::runtime_error("could not read PNG capture");
    check(width == ScreenWidth * (width / ScreenWidth) &&
              height == ScreenHeight * (width / ScreenWidth),
          "fixed 4:3 screen dimensions");
    if (canvas_coordinates) {
        int scale = width / ScreenWidth;
        x += (ScreenWidth - 64) / 2 * scale;
        y += (ScreenHeight - 64) / 2 * scale;
    }
    auto *bytes = pixels + 4 * (y * width + x);
    Color result{bytes[0], bytes[1], bytes[2], bytes[3]};
    stbi_image_free(pixels);
    return result;
}
} // namespace

int main() {
    auto temp = std::filesystem::temp_directory_path() /
                ("companion-layout-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(temp);
    try {
        {
            auto samples = temp / "samples";
            std::filesystem::create_directories(samples / "gba");
            std::filesystem::create_directories(samples / "snes");
            std::ofstream(samples / "gba" / "duplicate.json") << "{}";
            check(sample_data_path(samples, "duplicate") == samples / "gba" / "duplicate.json",
                  "system sample lookup");
            std::ofstream(samples / "snes" / "duplicate.json") << "{}";
            reject([&] { sample_data_path(samples, "duplicate"); });
            reject([&] { sample_data_path(samples, "missing"); });
        }
        for (const auto *id : {"gba-metroid-fusion", "gba-metroid-zero-mission",
                               "snes-super-metroid", "snes-super-mario-world"}) {
            auto path = resolve_layout(TEST_ASSET_DIR, id);
            auto layout = load_layout(path);
            validate_sample_data(layout, sample_data_path(TEST_SAMPLE_DIR, id));
            check(layout.native_pixels && layout.height == ScreenHeight &&
                      layout.width == ScreenWidth,
                  "native component canvas");
            auto sample = load_sample_data(sample_data_path(TEST_SAMPLE_DIR, id));
            check(!sample.values.empty() && sample.title.find("SIMULATED") != std::string::npos,
                  "workshop labeling and values");
        }
        {
            auto layout = load_layout(resolve_layout(TEST_ASSET_DIR, "gba-metroid-fusion"));
            auto sample = load_sample_data(sample_data_path(TEST_SAMPLE_DIR, "gba-metroid-fusion"));
            int checked = 0;
            for (const auto &element : layout.elements) {
                if (element.condition_field != "power_bombs_unlocked")
                    continue;
                sample.values["power_bombs_unlocked"] = 0;
                check(!visible(element, sample),
                      "locked Fusion power bomb component must be hidden");
                sample.values["power_bombs_unlocked"] = 1;
                check(visible(element, sample),
                      "unlocked Fusion power bomb component must be visible");
                ++checked;
            }
            check(checked == 2, "Fusion power bomb value and bar must require the ability");
        }
        {
            auto data = temp / "sample.json";
            write(data, Json{{"version", 1},
                             {"profile", "test"},
                             {"title", "Test"},
                             {"values", {{"energy", 5}, {"area_name", "CRATERIA"}}},
                             {"state", "DISCONNECTED"}});
            auto disconnected = load_sample_data(data);
            check(disconnected.values.empty() && disconnected.text_values.empty(),
                  "disconnected sample clears values");
            write(data, Json{{"version", 1},
                             {"profile", "test"},
                             {"title", "Test"},
                             {"values", {{"energy", 5}}},
                             {"state", "LIVE"}});
            check(load_sample_data(data).values.at("energy") == 5, "single sample data");
        }
        reject([] { resolve_layout(TEST_ASSET_DIR, "unknown"); });
        try {
            resolve_layout(TEST_ASSET_DIR, "metroid-fusion");
            throw std::runtime_error("missing profile unexpectedly accepted");
        } catch (const std::runtime_error &e) {
            auto message = std::string(e.what());
            check(message.find("system before the game name") != std::string::npos &&
                      message.find("gba-metroid-fusion") != std::string::npos,
                  "unknown profile suggests matching system-prefixed ID");
        }
        Sample sample;
        sample.state = "LIVE";
        sample.values = {{"energy", 25}, {"max_energy", 100}, {"seconds", 3}, {"room", 0xdf45}};
        check(format_text("E {energy} / {max_energy} TIME {seconds:02} ROOM {room:hex4}", sample) ==
                  "E 25 / 100 TIME 03 ROOM DF45",
              "template numeric formatting");
        sample.text_values["area_name"] = "WRECKED SHIP";
        check(format_text("{area_name} / ROOM {room:hex4}", sample) == "WRECKED SHIP / ROOM DF45",
              "text and numeric fields");
        reject([&] { format_text("{area_name:02}", sample); });
        reject([&] { format_text("{missing}", sample); });
        reject([&] { format_text("{energy", sample); });
        reject([&] { format_text("{energy:invalid}", sample); });
        auto file = temp / "layout.json";
        auto capture = temp / "frame.png";
        std::filesystem::copy_file(std::filesystem::path(TEST_FIXTURE_DIR) / "red.png",
                                   temp / "red.png");
        for (const auto *name : {"green.png", "blue.png", "yellow.png"})
            std::filesystem::copy_file(std::filesystem::path(TEST_FIXTURE_DIR) / name, temp / name);
        Json render_catalog = {{"version", 1},
                               {"profile", "test"},
                               {"components",
                                {{"bar",
                                  {{"type", "image_bar"},
                                   {"field", "energy"},
                                   {"maximum", "max_energy"},
                                   {"file", "green.png"},
                                   {"empty_file", "blue.png"}}},
                                 {"icon", {{"type", "image"}, {"file", "red.png"}}},
                                 {"label",
                                  {{"type", "text"},
                                   {"text", "{energy}"},
                                   {"color", "#FFFFFF"},
                                   {"visible", "data"}}}}}};
        write(temp / "components.json", render_catalog);
        Json layout = {{"profile", "test"},
                       {"width", 64},
                       {"height", 64},
                       {"background-color", "#000000"},
                       {"components", Json::array({{{"name", "bar"}, {"y", 16}},
                                                   {{"name", "icon"}},
                                                   {{"name", "label"}, {"y", 40}}})}};
        auto invalid = [&](const std::function<void(Json &)> &mutate) {
            auto copy = layout;
            mutate(copy);
            write(file, copy);
            reject([&] { load_layout(file); });
        };
        {
            auto with_text = layout;
            with_text["texts"] =
                Json::array({{{"text", "ENERGY"}, {"x", 2}, {"y", 30}, {"color", "#FF0000"}}});
            with_text["containers"] = Json::array(
                {{{"x", 4},
                  {"y", 4},
                  {"texts", Json::array({{{"text", "MISSILES"}, {"x", 1}, {"y", 2}}})}}});
            write(file, with_text);
            auto parsed = load_layout(file);
            check(parsed.elements[3].text == "ENERGY" &&
                      parsed.elements[3].color == Color({255, 0, 0, 255}),
                  "fixed text and color in layout");
            check(parsed.elements[4].x == 5 && parsed.elements[4].y == 6,
                  "fixed text uses container offset");
            with_text["texts"][0]["text"] = "{energy}";
            write(file, with_text);
            reject([&] { load_layout(file); });
        }
        invalid([](Json &j) { j["width"] = 0; });
        invalid([](Json &j) { j["width"] = ScreenWidth + 1; });
        invalid([](Json &j) { j["height"] = ScreenHeight + 1; });
        invalid([](Json &j) { j["background-image"] = "red.png"; });
        invalid([](Json &j) { j["background-image"] = "../red.png"; });
        invalid([](Json &j) { j["components"][0]["width"] = 100; });
        invalid([](Json &j) { j["components"][0]["colour"] = "#FF0000"; });
        invalid([](Json &j) { j["components"][1]["name"] = "bar"; });
        invalid([](Json &j) { j["version"] = 2; });
        invalid([](Json &j) {
            j = Json{{"version", 1}, {"canvas", Json::object()}, {"elements", Json::array()}};
        });
        auto bad_catalog = [&](const std::function<void(Json &)> &mutate) {
            auto copy = render_catalog;
            mutate(copy);
            write(temp / "components.json", copy);
            write(file, layout);
            reject([&] { load_layout(file); });
            write(temp / "components.json", render_catalog);
        };
        bad_catalog([](Json &j) { j["components"]["bar"]["field"] = 123; });
        bad_catalog([](Json &j) { j["components"]["bar"]["visible"] = "always"; });
        bad_catalog([](Json &j) { j["components"]["icon"]["file"] = "../red.png"; });
        bad_catalog([](Json &j) { j["components"]["icon"]["file"] = "missing.png"; });
        bad_catalog([](Json &j) { j["components"]["label"]["text"] = "{energy:bad}"; });
        bad_catalog([](Json &j) { j["components"]["label"]["text"] = "ENERGY"; });
        write(file, layout);
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        SDL_setenv("SDL_RENDER_DRIVER", "software", 1);
        {
            Json artwork = {{"profile", "test"},
                            {"width", 64},
                            {"height", 64},
                            {"images", Json::array({{{"image", "green.png"}, {"x", 4}, {"y", 4}}})},
                            {"components", Json::array({{{"name", "icon"}, {"x", 4}, {"y", 4}}})},
                            {"containers",
                             Json::array({{{"x", 20},
                                           {"y", 20},
                                           {"images", Json::array({{{"image", "green.png"}}})}}})}};
            write(file, artwork);
            Panel panel(TEST_ASSET_DIR, file, 1, {}, true);
            SDL_Window *hiddenWindow = nullptr;
            for (Uint32 id = 1; id < 100 && !hiddenWindow; ++id)
                hiddenWindow = SDL_GetWindowFromID(id);
            check(hiddenWindow && (SDL_GetWindowFlags(hiddenWindow) & SDL_WINDOW_HIDDEN),
                  "capture panel remains hidden");
            Sample waiting;
            panel.draw(waiting);
            const auto snapshot = temp / "snapshot.png";
            panel.capture_snapshot(snapshot);
            panel.capture(capture);
            check(pixel(snapshot, 4, 4) == pixel(capture, 4, 4),
                  "snapshot preserves the current frame before presentation");
            check(pixel(capture, 4, 4) == Color({255, 0, 0, 255}) &&
                      pixel(capture, 5, 4) == Color({0, 255, 0, 255}) &&
                      pixel(capture, 20, 20) == Color({0, 255, 0, 255}),
                  "components render above decorative PNGs; container images render while waiting");
            write(file, layout);
        }
        {
            Panel panel(TEST_ASSET_DIR, {}, 1, "snes-super-metroid");
            Sample waiting;
            waiting.title = "Super Metroid";
            panel.draw(waiting);
            panel.capture(capture);
            auto game_layout = load_layout(resolve_layout(TEST_ASSET_DIR, "snes-super-metroid"));
            auto expected = game_layout.background;
            check(pixel(capture, 0, 0, false) == expected &&
                      pixel(capture, 8, 20, false) == expected &&
                      pixel(capture, 8, 38, false) == expected,
                  "known profile renders its background without waiting diagnostics");
            bool title_visible = false;
            for (const auto &element : game_layout.elements)
                if (element.type == "text" && element.text == "Super Metroid" &&
                    element.visibility == "always")
                    for (int y = element.y; y < element.y + 5; ++y)
                        for (int x = element.x; x < element.x + 3; ++x)
                            title_visible |= pixel(capture, x, y, false) != expected;
            check(title_visible, "game title remains visible while waiting");
            waiting.profile = "gba-metroid-fusion";
            panel.draw(waiting);
            panel.capture(capture);
            expected = load_layout(resolve_layout(TEST_ASSET_DIR, "gba-metroid-fusion")).background;
            check(pixel(capture, 0, 0, false) == expected,
                  "verified profile can select a different layout");
        }
        {
            Panel panel(TEST_ASSET_DIR);
            for (const auto *id : {"gba-metroid-fusion", "snes-super-metroid",
                                   "gba-metroid-zero-mission", "snes-super-mario-world"}) {
                auto path = resolve_layout(TEST_ASSET_DIR, id);
                panel.draw(load_sample_data(sample_data_path(TEST_SAMPLE_DIR, id)));
                panel.capture(capture);
                check(std::filesystem::file_size(capture) > 0,
                      "automatic per-profile layout selection");
            }
        }
        {
            Panel panel(TEST_ASSET_DIR, file);
            panel.draw(sample);
            panel.capture(capture);
            check(pixel(capture, 1, 18) == Color({0, 255, 0, 255}), "bar fill follows ratio");
            check(pixel(capture, 3, 18) == Color({0, 0, 255, 255}), "bar track follows ratio");
            check(pixel(capture, 0, 0) == Color({255, 0, 0, 255}), "PNG decoded and rendered");
            sample.values["energy"] = 200;
            panel.draw(sample);
            panel.capture(capture);
            check(pixel(capture, 7, 18) == Color({0, 255, 0, 255}), "bar clamps over maximum");
            sample.values["max_energy"] = 0;
            panel.draw(sample);
            panel.capture(capture);
            check(pixel(capture, 1, 18) == Color({0, 0, 255, 255}),
                  "zero capacity draws empty bar");
            Sample disconnected;
            disconnected.state = "DISCONNECTED";
            panel.draw(disconnected);
            panel.capture(capture);
            check(pixel(capture, 1, 18) == Color({0, 0, 0, 255}),
                  "disconnect hides data instead of stale bar");
            auto changed = render_catalog;
            changed["components"]["bar"]["file"] = "yellow.png";
            write(temp / "components.json", changed);
            panel.reload();
            sample.values["energy"] = 25;
            sample.values["max_energy"] = 100;
            panel.draw(sample);
            panel.capture(capture);
            check(pixel(capture, 1, 18) == Color({255, 255, 0, 255}),
                  "catalog PNG change reloads without compilation");
            std::ofstream(file) << "{ incomplete";
            reject([&] { panel.reload(); });
            panel.draw(sample);
            panel.capture(capture);
            check(pixel(capture, 1, 18) == Color({255, 255, 0, 255}),
                  "failed reload keeps last valid layout");
            write(file, layout);
            std::ofstream(temp / "red.png") << "not a PNG";
            reject([&] { panel.reload(); });
            panel.draw(sample);
            panel.capture(capture);
            check(pixel(capture, 0, 0) == Color({255, 0, 0, 255}),
                  "failed PNG reload keeps old texture");
        }
        // A component fixture covers the designer contract, native size and held-item selection.
        Json catalog = {
            {"version", 1},
            {"components",
             {{"icon", {{"type", "image"}, {"file", "green.png"}}},
              {"unused", {{"type", "image"}, {"file", "not-created-yet.png"}}},
              {"reserve",
               {{"type", "state_image"},
                {"field", "item_box"},
                {"states", {{"1", "green.png"}, {"2", "blue.png"}, {"3", "yellow.png"}}},
                {"visible", "data"}}}}}};
        write(temp / "components.json", catalog);
        Json v2 = {{"profile", "test"},
                   {"width", 64},
                   {"height", 64},
                   {"background-color", "#000000"},
                   {"components", Json::array({{{"name", "icon"}, {"x", 4}, {"y", 4}}})}};
        write(file, v2);
        auto natural = load_layout(file);
        check(natural.elements[0].width == 8 && natural.elements[0].height == 8,
              "component size comes from PNG");
        auto bad = v2;
        bad["components"][0]["width"] = 32;
        write(file, bad);
        reject([&] { load_layout(file); });
        bad = v2;
        bad["components"][0]["name"] = "unknown";
        write(file, bad);
        reject([&] { load_layout(file); });
        auto empty = v2;
        empty["components"] = Json::array();
        write(file, empty);
        check(load_layout(file).elements.empty(), "all components may be omitted");
        v2["components"][0]["name"] = "reserve";
        write(file, v2);
        {
            Panel panel(TEST_ASSET_DIR, file);
            Sample held;
            held.state = "LIVE";
            for (auto [value, color] : std::map<int, Color>{
                     {1, {0, 255, 0, 255}}, {2, {0, 0, 255, 255}}, {3, {255, 255, 0, 255}}}) {
                held.values["item_box"] = value;
                panel.draw(held);
                panel.capture(capture);
                check(pixel(capture, 5, 5) == color, "reserve PNG follows item value");
            }
            held.values["item_box"] = 0;
            panel.draw(held);
            panel.capture(capture);
            check(pixel(capture, 5, 5) == Color({0, 0, 0, 255}),
                  "empty reserve has no item sprite");
            held.values["item_box"] = 1;
            panel.set_scale(2);
            panel.draw(held);
            panel.capture(capture);
            check(pixel(capture, 10, 10) == Color({0, 255, 0, 255}),
                  "global scale doubles PNG and coordinates together");
        }
        auto grouped = v2;
        grouped["components"] = Json::array({{{"name", "icon"}, {"x", 12}, {"y", 12}}});
        grouped["containers"] = Json::array(
            {{{"x", 12}, {"y", 12}, {"components", Json::array({{{"name", "reserve"}}})}}});
        write(file, grouped);
        auto parsed = load_layout(file);
        check(parsed.components.size() == 1 && parsed.containers.size() == 1 &&
                  parsed.containers[0].components[0].x == 0,
              "typed containers and default child coordinates");
        check(parsed.elements[1].x == 12 && parsed.elements[1].y == 12,
              "container offset applied to final position");
        {
            Panel panel(TEST_ASSET_DIR, file);
            Sample held;
            held.values["item_box"] = 2;
            panel.draw(held);
            panel.capture(capture);
            check(pixel(capture, 13, 13) == Color({0, 0, 255, 255}),
                  "container children render after direct components");
        }
        grouped.erase("components");
        write(file, grouped);
        check(load_layout(file).elements.size() == 1, "container-only layout");
        grouped["containers"][0].erase("x");
        grouped["containers"][0].erase("y");
        write(file, grouped);
        check(load_layout(file).elements[0].x == 0, "container coordinates default to zero");
        auto outside = grouped;
        outside["containers"][0]["x"] = 60;
        write(file, outside);
        reject([&] { load_layout(file); });
        auto nested = grouped;
        nested["containers"][0]["containers"] = Json::array();
        write(file, nested);
        reject([&] { load_layout(file); });
        grouped.erase("containers");
        write(file, grouped);
        check(load_layout(file).elements.empty(),
              "background-only layout with omitted collections");
        check(integer_game_scale(256, 224, 256, 224) == 1 &&
                  integer_game_scale(512, 448, 256, 224) == 2,
              "game scale 1x and 2x");
        check(integer_game_scale(600, 500, 256, 224) == 2,
              "integer game scale uses fitted viewport");
        auto game_log = temp / "retroarch.log";
        std::ofstream(game_log)
            << "Created 3 swapchain images with size (512, 448) and contents scale 2.0\n";
        check(game_log_scale(game_log, 256, 224) == 1,
              "framebuffer scale accounts for Retina backing");
        std::ofstream(game_log, std::ios::app)
            << "Created 3 swapchain images with size (1024, 896) and contents scale 2.0\n";
        check(game_log_scale(game_log, 256, 224) == 2,
              "framebuffer resize uses most recent actual dimensions");
        std::filesystem::remove_all(temp);
        std::cout << checks << " layout and renderer checks passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        std::filesystem::remove_all(temp);
        return 1;
    }
}
