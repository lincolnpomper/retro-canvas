#include "capture_console.hpp"
#include <stb/stb_image_write.h>
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
namespace fs = std::filesystem;

void makeArchive(const fs::path &output, const fs::path &image, bool unsafe) {
    std::ifstream file(image, std::ios::binary);
    std::vector<char> data((std::istreambuf_iterator<char>(file)), {});
    std::ofstream out(output, std::ios::binary);
    for (const std::string name : {unsafe ? "../escape.png" : "top.png", "bottom.png"}) {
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
        std::array<char, 512> pad{};
        out.write(pad.data(), (512 - data.size() % 512) % 512);
    }
    std::array<char, 1024> end{};
    out.write(end.data(), end.size());
}

int main(int argc, char **) {
    if (argc > 1) {
        _setmode(_fileno(stdin), _O_BINARY);
        std::string script((std::istreambuf_iterator<char>(std::cin)), {});
        if (script.find('\r') != std::string::npos ||
            script.find("grim -s 1 -o DSI-2") == std::string::npos ||
            script.find("grim -s 1 -o DSI-1") == std::string::npos)
            return 2;
        wchar_t value[32768]{};
        if (!GetEnvironmentVariableW(L"RETRO_CANVAS_TEST_ARCHIVE", value, 32768))
            return 1;
        std::ifstream in(fs::path(value), std::ios::binary);
        _setmode(_fileno(stdout), _O_BINARY);
        std::cout << in.rdbuf();
        return in.bad() ? 1 : 0;
    }
    const auto root = fs::temp_directory_path() /
                      (L"retro capture test-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                       std::to_wstring(GetTickCount64()));
    try {
        fs::create_directories(root);
        auto image = root / L"source.png", archive = root / L"archive.tar";
        std::vector<unsigned char> pixels(1024 * 768 * 3, 0x60);
        if (!stbi_write_png(image.string().c_str(), 1024, 768, 3, pixels.data(), 1024 * 3))
            throw std::runtime_error("PNG fixture failed");
        makeArchive(archive, image, false);
        SetEnvironmentVariableW(L"RETRO_CANVAS_TEST_ARCHIVE", archive.c_str());
        wchar_t exe[32768]{};
        GetModuleFileNameW(nullptr, exe, 32768);
        auto shots = root / L"capturas-\u00e7";
        companion::Json settings = {{"screenshots", shots.u8string()},
                                    {"console_host", "fake-console"}};
        std::ostringstream events;
        auto *old = std::cout.rdbuf(events.rdbuf());
        try {
            cli::capture_console(settings, exe, true);
        } catch (...) {
            std::cout.rdbuf(old);
            throw;
        }
        std::cout.rdbuf(old);
        auto event = companion::Json::parse(events.str());
        if (event.value("event", std::string()) != "capture_complete" ||
            !fs::is_regular_file(fs::u8path(event.at("top").get<std::string>())) ||
            !fs::is_regular_file(fs::u8path(event.at("bottom").get<std::string>())))
            throw std::runtime_error("Capture event or pair missing");
        std::vector<unsigned char> small(640 * 480 * 3, 0x42);
        if (!stbi_write_png(image.string().c_str(), 640, 480, 3, small.data(), 640 * 3))
            throw std::runtime_error("640x480 PNG fixture failed");
        makeArchive(archive, image, false);
        std::ostringstream small_events;
        old = std::cout.rdbuf(small_events.rdbuf());
        try {
            cli::capture_console(settings, exe, true);
        } catch (...) {
            std::cout.rdbuf(old);
            throw;
        }
        std::cout.rdbuf(old);
        auto small_event = companion::Json::parse(small_events.str());
        auto read_file = [](const fs::path &path) {
            std::ifstream f(path, std::ios::binary);
            return std::vector<char>((std::istreambuf_iterator<char>(f)), {});
        };
        if (read_file(fs::u8path(small_event.at("top").get<std::string>())) != read_file(image) ||
            read_file(fs::u8path(small_event.at("bottom").get<std::string>())) != read_file(image))
            throw std::runtime_error("640x480 screenshots changed during capture");
        makeArchive(archive, image, true);
        bool rejected = false;
        try {
            cli::capture_console(settings, exe);
        } catch (...) {
            rejected = true;
        }
        if (!rejected || fs::exists(root / L"escape.png"))
            throw std::runtime_error("Unsafe archive accepted");
        SetEnvironmentVariableW(L"RETRO_CANVAS_TEST_ARCHIVE", nullptr);
        fs::remove_all(root);
        return 0;
    } catch (const std::exception &e) {
        SetEnvironmentVariableW(L"RETRO_CANVAS_TEST_ARCHIVE", nullptr);
        std::error_code ec;
        fs::remove_all(root, ec);
        std::cerr << e.what() << '\n';
        return 1;
    }
}
