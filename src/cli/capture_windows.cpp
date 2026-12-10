#include "capture_windows.hpp"
#include <stb/stb_image.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
using FileState = std::pair<fs::file_time_type, uintmax_t>;

std::map<fs::path, FileState> screenshots(const fs::path &directory) {
    std::map<fs::path, FileState> result;
    for (const auto &entry : fs::directory_iterator(directory)) {
        std::error_code ec;
        const auto name = entry.path().filename().u8string();
        if (entry.path().extension() != ".png" || name.rfind("panel-", 0) == 0 ||
            !entry.is_regular_file(ec) || ec)
            continue;
        const auto time = entry.last_write_time(ec);
        if (ec)
            continue;
        const auto size = entry.file_size(ec);
        if (!ec)
            result.emplace(entry.path(), FileState{time, size});
    }
    return result;
}

std::vector<unsigned char> png(const fs::path &path) {
    const auto size = fs::file_size(path);
    if (size == 0 || size > 32U * 1024 * 1024)
        throw std::runtime_error("Invalid screenshot size.");
    std::ifstream input(path, std::ios::binary);
    std::vector<unsigned char> bytes(static_cast<size_t>(size));
    if (!input.read(reinterpret_cast<char *>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("Cannot read screenshot.");
    constexpr std::array<unsigned char, 8> signature{137, 80, 78, 71, 13, 10, 26, 10};
    if (bytes.size() < signature.size() ||
        !std::equal(signature.begin(), signature.end(), bytes.begin()))
        throw std::runtime_error("Screenshot is not a PNG.");
    int width = 0, height = 0, channels = 0;
    if (!stbi_info_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height,
                               &channels) ||
        width < 1 || height < 1 || width > 32768 || height > 32768 ||
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height) > 64U * 1024 * 1024)
        throw std::runtime_error("Invalid screenshot dimensions or PNG.");
    auto *pixels = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width,
                                         &height, &channels, 4);
    if (!pixels)
        throw std::runtime_error("Cannot decode screenshot PNG.");
    stbi_image_free(pixels);
    return bytes;
}

void write(const fs::path &path, const std::vector<unsigned char> &bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out)
        throw std::runtime_error("Cannot write screenshot.");
}

std::string suffix() {
    static constexpr char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    std::random_device random;
    std::string result;
    for (int i = 0; i < 8; ++i)
        result += chars[random() % 36];
    return result;
}

std::string timestamp() {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm time{};
#ifdef _WIN32
    localtime_s(&time, &now);
#else
    localtime_r(&now, &time);
#endif
    std::ostringstream result;
    result << std::put_time(&time, "%Y%m%d-%H%M%S");
    return result.str();
}

struct RequestCleanup {
    fs::path path;

    ~RequestCleanup() {
        std::error_code ec;
        fs::remove_all(path, ec);
        if (ec)
            std::cerr << "Cannot remove capture request: " << ec.message() << '\n';
    }
};
} // namespace

void capture_windows(const Json &settings, const fs::path &session, bool json) {
    if (session.empty() || !session.is_absolute() || !fs::is_directory(session) ||
        !fs::is_directory(session / "captures"))
        throw std::runtime_error("A running Windows game session is required.");
    const auto request = session / "capture-request";
    if (!fs::create_directory(request))
        throw std::runtime_error(
            "A capture is already in progress or its request directory was left behind.");
    RequestCleanup cleanup{request};
    const auto before = screenshots(session / "captures");
    {
        std::ofstream pending(request / "pending", std::ios::binary);
        pending << "capture\n";
        pending.close();
        if (!pending)
            throw std::runtime_error("Cannot request game capture.");
    }

    fs::path game;
    FileState previous{};
    bool stable = false;
    std::vector<unsigned char> top_bytes, bottom_bytes;
    std::string image_error;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline) {
        if (fs::is_regular_file(request / "error")) {
            std::ifstream in(request / "error", std::ios::binary);
            const std::string detail((std::istreambuf_iterator<char>(in)), {});
            throw std::runtime_error(detail.empty() ? "The panel could not capture the session."
                                                    : detail);
        }
        if (fs::is_regular_file(request / "sent")) {
            const auto current = screenshots(session / "captures");
            auto newest = current.end();
            for (auto it = current.begin(); it != current.end(); ++it) {
                const auto old = before.find(it->first);
                if ((old == before.end() || old->second != it->second) &&
                    (newest == current.end() || newest->second.first < it->second.first))
                    newest = it;
            }
            if (newest != current.end()) {
                stable = newest->first == game && newest->second == previous;
                game = newest->first;
                previous = newest->second;
            }
            if (stable && fs::is_regular_file(request / "bottom.png")) {
                try {
                    top_bytes = png(game);
                    bottom_bytes = png(request / "bottom.png");
                    break;
                } catch (const std::exception &error) {
                    image_error = error.what();
                    top_bytes.clear();
                    bottom_bytes.clear();
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (top_bytes.empty() || bottom_bytes.empty()) {
        if (!image_error.empty())
            throw std::runtime_error(image_error);
        throw std::runtime_error(
            "The game or panel did not produce a screenshot. Check that the session is running.");
    }
    const auto output = fs::u8path(settings.at("screenshots").get<std::string>());
    fs::create_directories(output);
    fs::path scratch;
    std::string id;
    for (int i = 0; i < 100; ++i) {
        id = suffix();
        scratch = output / (".screenshot." + id);
        if (fs::create_directory(scratch))
            break;
        scratch.clear();
    }
    if (scratch.empty())
        throw std::runtime_error("Cannot create screenshot workspace.");
    RequestCleanup scratch_cleanup{scratch};
    write(scratch / "top.png", top_bytes);
    write(scratch / "bottom.png", bottom_bytes);
    const auto prefix = "screenshot-" + timestamp() + "-" + id;
    const auto top = output / (prefix + "-top.png"), bottom = output / (prefix + "-bottom.png");
    fs::copy_file(scratch / "top.png", top);
    try {
        fs::copy_file(scratch / "bottom.png", bottom);
    } catch (...) {
        std::error_code ec;
        fs::remove(top, ec);
        if (ec)
            std::cerr << "Cannot remove incomplete screenshot pair: " << ec.message() << '\n';
        throw;
    }
    if (json)
        std::cout << Json{{"version", 1},
                          {"event", "capture_complete"},
                          {"top", top.u8string()},
                          {"bottom", bottom.u8string()}}
                         .dump()
                  << '\n';
    else
        std::cout << top.u8string() << '\n' << bottom.u8string() << '\n';
}
} // namespace cli
