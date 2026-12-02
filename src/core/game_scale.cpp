#include "game_scale.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <fstream>
#include <regex>

namespace companion {
int integer_game_scale(double width, double height, int native_width, int native_height) {
    if (native_width < 1 || native_height < 1 || !std::isfinite(width) || !std::isfinite(height))
        throw std::invalid_argument("invalid game dimensions");
    return std::clamp(static_cast<int>(std::floor(
                          std::min(width / native_width, height / native_height) + 0.001)),
                      1, 16);
}

namespace {
std::optional<std::string> read_log_tail(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return std::nullopt;
    auto size = in.tellg();
    if (size <= 0)
        return std::nullopt;
    auto start = std::max<std::streamoff>(0, static_cast<std::streamoff>(size) - 65536);
    in.seekg(start);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::optional<int> parse_log_scale(const std::string &text, int native_width, int native_height) {
    static const std::regex frame(
        R"(Created [0-9]+ swapchain images with size \(([0-9]+), ([0-9]+)\) and contents scale ([0-9.]+))");
    std::optional<int> result;
    for (std::sregex_iterator it(text.begin(), text.end(), frame), end; it != end; ++it) {
        double backing = std::stod((*it)[3]);
        if (backing > 0 && std::isfinite(backing))
            result = integer_game_scale(std::stod((*it)[1]) / backing,
                                        std::stod((*it)[2]) / backing, native_width, native_height);
    }
    return result;
}
} // namespace

std::optional<int> game_log_scale(const std::filesystem::path &path, int native_width,
                                  int native_height) {
    // RetroArch/MoltenVK reports framebuffer and backing scale on resize.
    auto text = read_log_tail(path);
    return text ? parse_log_scale(*text, native_width, native_height) : std::nullopt;
}

} // namespace companion
