#include "capture_console.hpp"
#include <stb/stb_image_write.h>
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
namespace fs = std::filesystem;
using companion::Json;

namespace {
std::string quote(const fs::path &p) {
    std::string s = "'";
    for (auto c : p.string())
        s += c == '\'' ? "'\\''" : std::string(1, c);
    return s + "'";
}

void archive(const fs::path &path, const fs::path &image, bool invalid,
             const fs::path &bottom_image = {}) {
    std::ofstream out(path, std::ios::binary);
    for (const std::string &name :
         {std::string(invalid ? "../escape.png" : "top.png"), std::string("bottom.png")}) {
        std::ifstream image_file(
            name == "bottom.png" && !bottom_image.empty() ? bottom_image : image, std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(image_file)), {});
        std::array<char, 512> h{};
        std::copy(name.begin(), name.end(), h.begin());
        std::snprintf(h.data() + 100, 8, "%07o", 0644);
        std::snprintf(h.data() + 108, 8, "%07o", 0);
        std::snprintf(h.data() + 116, 8, "%07o", 0);
        std::snprintf(h.data() + 124, 12, "%011lo", static_cast<unsigned long>(data.size()));
        std::snprintf(h.data() + 136, 12, "%011o", 0);
        std::fill(h.begin() + 148, h.begin() + 156, ' ');
        h[156] = '0';
        std::copy_n("ustar", 5, h.begin() + 257);
        unsigned sum = 0;
        for (unsigned char c : h)
            sum += c;
        std::snprintf(h.data() + 148, 8, "%06o", sum);
        h[154] = '\0';
        h[155] = ' ';
        out.write(h.data(), h.size());
        out.write(data.data(), data.size());
        std::array<char, 512> padding{};
        out.write(padding.data(), (512 - data.size() % 512) % 512);
    }
    std::array<char, 1024> end{};
    out.write(end.data(), end.size());
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro console capture-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root);
        auto image = root / "source.png";
        std::vector<unsigned char> pixels(1024 * 768 * 3, 0x60);
        if (!stbi_write_png(image.string().c_str(), 1024, 768, 3, pixels.data(), 1024 * 3))
            throw std::runtime_error("fixture PNG failed");
        auto tar = root / "archive.tar";
        archive(tar, image, false);
        auto fake = root / "ssh";
        {
            std::ofstream f(fake);
            f << "#!/bin/sh\ncat " << quote(tar) << "\n";
        }
        fs::permissions(fake, fs::perms::owner_all);
        auto shots = root / "screens";
        Json settings = {{"screenshots", shots.string()}, {"console_host", "fake-console"}};
        auto no_console = settings;
        no_console["console_host"] = "";
        try {
            cli::capture_console(no_console, fake);
            throw std::runtime_error("capture without a console was accepted");
        } catch (const std::runtime_error &error) {
            if (std::string(error.what()).find("No console configured") == std::string::npos)
                throw;
        }
        cli::capture_console(settings, fake);
        int top = 0, bottom = 0;
        for (const auto &e : fs::directory_iterator(shots)) {
            auto n = e.path().filename().string();
            top += n.find("-top.png") != std::string::npos;
            bottom += n.find("-bottom.png") != std::string::npos;
        }
        if (top != 1 || bottom != 1)
            throw std::runtime_error("console screenshot pair missing");
        auto path = (root / "missing").string() + ":" + root.string() + ":/usr/bin:/bin";
        if (setenv("PATH", path.c_str(), 1) != 0)
            throw std::runtime_error("cannot set test PATH");
        cli::capture_console(settings);
        top = 0;
        bottom = 0;
        for (const auto &e : fs::directory_iterator(shots)) {
            auto n = e.path().filename().string();
            top += n.find("-top.png") != std::string::npos;
            bottom += n.find("-bottom.png") != std::string::npos;
        }
        if (top != 2 || bottom != 2)
            throw std::runtime_error("PATH lookup did not produce a screenshot pair");
        std::ostringstream events;
        auto *old = std::cout.rdbuf(events.rdbuf());
        cli::capture_console(settings, fake, true);
        std::cout.rdbuf(old);
        auto event = Json::parse(events.str());
        if (event.value("version", 0) != 1 ||
            event.value("event", std::string()) != "capture_complete" ||
            !fs::is_regular_file(event.at("top").get<std::string>()) ||
            !fs::is_regular_file(event.at("bottom").get<std::string>()))
            throw std::runtime_error("invalid capture event");
        auto small = root / "small.png";
        std::vector<unsigned char> small_pixels(640 * 480 * 3, 0x42);
        if (!stbi_write_png(small.string().c_str(), 640, 480, 3, small_pixels.data(), 640 * 3))
            throw std::runtime_error("640x480 PNG fixture failed");
        // A future device can have different resolutions on its two screens.
        archive(tar, small, false, image);
        std::ostringstream mixed_events;
        old = std::cout.rdbuf(mixed_events.rdbuf());
        try {
            cli::capture_console(settings, fake, true);
        } catch (...) {
            std::cout.rdbuf(old);
            throw;
        }
        std::cout.rdbuf(old);
        auto mixed = Json::parse(mixed_events.str());
        auto read_file = [](const fs::path &path) {
            std::ifstream f(path, std::ios::binary);
            return std::vector<char>((std::istreambuf_iterator<char>(f)), {});
        };
        if (read_file(mixed.at("top").get<std::string>()) != read_file(small) ||
            read_file(mixed.at("bottom").get<std::string>()) != read_file(image))
            throw std::runtime_error("Mixed-resolution screenshots changed or were swapped");
        auto invalid_png = root / "invalid.png";
        {
            auto bytes = read_file(small);
            // An unreasonably large IHDR must be rejected before decoding.
            bytes[16] = 0x7f;
            std::ofstream out(invalid_png, std::ios::binary);
            out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        archive(tar, invalid_png, false);
        bool oversized_rejected = false;
        try {
            cli::capture_console(settings, fake);
        } catch (const std::exception &) {
            oversized_rejected = true;
        }
        if (!oversized_rejected)
            throw std::runtime_error("Oversized PNG accepted");
        archive(tar, image, true);
        bool rejected = false;
        try {
            cli::capture_console(settings, fake);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected || fs::exists(root / "escape.png"))
            throw std::runtime_error("unsafe archive accepted");
        fs::remove_all(root);
        std::cout << "PASS: simulated SSH capture and unsafe archive rejection\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
