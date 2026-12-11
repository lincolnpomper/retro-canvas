#include "placeholders.hpp"
#include <stb/stb_image_write.h>
#include <array>
#include <algorithm>
#include <cerrno>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace fs = std::filesystem;

namespace cli {
namespace {
void append(void *context, void *data, int size) {
    auto &out = *static_cast<std::vector<unsigned char> *>(context);
    auto *p = static_cast<unsigned char *>(data);
    out.insert(out.end(), p, p + size);
}

void write_new(const fs::path &path, const std::vector<unsigned char> &data) {
#ifdef _WIN32
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot create file: " + path.string());
    size_t offset = 0;
    bool ok = true;
    while (offset < data.size()) {
        DWORD n = 0;
        auto size = static_cast<DWORD>(std::min<size_t>(data.size() - offset, 1024 * 1024));
        if (!WriteFile(file, data.data() + offset, size, &n, nullptr) || !n) {
            ok = false;
            break;
        }
        offset += n;
    }
    if (!CloseHandle(file))
        ok = false;
#else
    int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (file < 0)
        throw std::runtime_error("Cannot create file: " + path.string());
    size_t offset = 0;
    bool ok = true;
    while (offset < data.size()) {
        auto n = ::write(file, data.data() + offset, data.size() - offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            ok = false;
            break;
        }
        offset += static_cast<size_t>(n);
    }
    if (::close(file) != 0)
        ok = false;
#endif
    if (!ok) {
        std::error_code ignored;
        fs::remove(path, ignored);
        throw std::runtime_error("Cannot write file: " + path.string());
    }
}
} // namespace

std::vector<fs::path> mario_placeholders(const fs::path &output) {
    struct Item {
        const char *name;
        std::array<unsigned char, 4> color;
    };

    const std::array<Item, 4> items{{{"reserve-item-mushroom.png", {239, 83, 80, 255}},
                                     {"reserve-item-flower.png", {255, 159, 67, 255}},
                                     {"reserve-item-star.png", {255, 224, 102, 255}},
                                     {"reserve-item-feather.png", {99, 179, 255, 255}}}};
    std::vector<fs::path> targets;
    for (const auto &item : items)
        targets.push_back(output / item.name);
    targets.push_back(output / "reserve-box.png");
    for (const auto &path : targets)
        if (fs::exists(path) || fs::is_symlink(path))
            throw std::runtime_error("Refusing to overwrite existing artwork: " + path.string());
    fs::create_directories(output);
    std::vector<fs::path> written;
    try {
        for (size_t i = 0; i < targets.size(); ++i) {
            int width = i < items.size() ? 16 : 24, height = width;
            std::vector<unsigned char> pixels(static_cast<size_t>(width * height * 4));
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x) {
                    std::array<unsigned char, 4> color{};
                    if (i < items.size()) {
                        color = items[i].color;
                        if (x == 0 || y == 0 || x == 15 || y == 15)
                            for (int c = 0; c < 3; ++c)
                                color[c] /= 2;
                    } else if (std::min({x, y, 23 - x, 23 - y}) < 2)
                        color = {93, 190, 230, 255};
                    auto offset = static_cast<size_t>((y * width + x) * 4);
                    for (size_t c = 0; c < 4; ++c)
                        pixels[offset + c] = color[c];
                }
            std::vector<unsigned char> png;
            if (!stbi_write_png_to_func(append, &png, width, height, 4, pixels.data(), width * 4))
                throw std::runtime_error("Cannot encode placeholder PNG.");
            write_new(targets[i], png);
            written.push_back(targets[i]);
        }
    } catch (...) {
        std::error_code ignored;
        for (const auto &path : written)
            fs::remove(path, ignored);
        throw;
    }
    return targets;
}
} // namespace cli
