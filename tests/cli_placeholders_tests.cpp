#include "placeholders.hpp"
#include <stb/stb_image.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-placeholder-test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto files = cli::mario_placeholders(root);
        if (files.size() != 5)
            throw std::runtime_error("Expected five PNGs");
        for (const auto &file : files) {
            int w = 0, h = 0, channels = 0;
            auto *pixels = stbi_load(file.string().c_str(), &w, &h, &channels, 4);
            if (!pixels)
                throw std::runtime_error("Invalid placeholder PNG");
            bool box = file.filename() == "reserve-box.png";
            if (w != (box ? 24 : 16) || h != w) {
                stbi_image_free(pixels);
                throw std::runtime_error("Wrong placeholder dimensions");
            }
            if (box && (pixels[3] != 255 || pixels[(12 * 24 + 12) * 4 + 3] != 0)) {
                stbi_image_free(pixels);
                throw std::runtime_error("Wrong placeholder transparency");
            }
            stbi_image_free(pixels);
        }
        std::ifstream before(files[0], std::ios::binary);
        std::string original((std::istreambuf_iterator<char>(before)), {});
        before.close();
        bool rejected = false;
        try {
            cli::mario_placeholders(root);
        } catch (const std::exception &) {
            rejected = true;
        }
        std::ifstream after(files[0], std::ios::binary);
        std::string unchanged((std::istreambuf_iterator<char>(after)), {});
        after.close();
        if (!rejected || original != unchanged)
            throw std::runtime_error("Existing artwork was overwritten");
        fs::remove_all(root);
        std::cout << "PASS: native placeholders, dimensions and overwrite protection\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
