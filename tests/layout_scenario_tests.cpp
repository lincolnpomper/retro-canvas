#include "layout.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
using namespace companion;

int main() {
    auto temp = std::filesystem::temp_directory_path() /
                ("layout-scenarios-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(temp);
    try {
        std::filesystem::copy_file(std::filesystem::path(TEST_FIXTURE_DIR) / "green.png",
                                   temp / "tile.png");
        Json definitions = {{"version", 1},
                            {"profile", "layout-test"},
                            {"components",
                             {{"one", {{"type", "image"}, {"file", "tile.png"}}},
                              {"two", {{"type", "image"}, {"file", "tile.png"}}}}}};
        std::ofstream(temp / "components.json") << definitions;
        Json cases;
        std::ifstream(std::filesystem::path(TEST_FIXTURE_DIR) / "layout-scenarios.json") >> cases;
        for (const auto &scenario : cases) {
            auto path = temp / "layout.json";
            std::ofstream(path) << scenario.at("layout");
            bool rejected = false;
            Layout loaded;
            try {
                loaded = load_layout(path);
            } catch (const std::exception &) {
                rejected = true;
            }
            if (rejected != scenario.at("reject").get<bool>())
                throw std::runtime_error("acceptance mismatch: " +
                                         scenario.at("name").get<std::string>());
            if (!rejected) {
                Json actual = Json::array();
                for (const auto &element : loaded.elements)
                    actual.push_back({{"name", element.id}, {"x", element.x}, {"y", element.y}});
                if (actual != scenario.at("positions"))
                    throw std::runtime_error("positions or draw order mismatch: " +
                                             scenario.at("name").get<std::string>());
            }
            std::cout << "PASS " << scenario.at("name") << '\n';
        }
        std::filesystem::remove_all(temp);
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        std::filesystem::remove_all(temp);
        return 1;
    }
}
