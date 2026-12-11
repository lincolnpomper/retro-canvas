#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace retro_canvas::windows::workshop {
namespace image_catalog_detail {
inline bool inside(const std::filesystem::path &path, const std::filesystem::path &parent) {
    const auto relative = std::filesystem::relative(path, parent);
    return !relative.empty() && !relative.is_absolute() && *relative.begin() != L"..";
}
} // namespace image_catalog_detail

inline std::vector<std::string> loadImageCatalog(const std::filesystem::path &workspace,
                                                 const std::string &profile,
                                                 const std::filesystem::path &layout) {
    namespace fs = std::filesystem;
    auto package = layout.parent_path();
    if (!fs::exists(package / L"components.json")) {
        const auto assets = fs::canonical(workspace / L"profile");
        std::ifstream input(assets / L"index.json");
        const auto index = nlohmann::json::parse(input);
        const auto relative = index.at("profiles").at(profile).get<std::string>();
        const auto indexed = fs::canonical(assets / fs::u8path(relative));
        if (!image_catalog_detail::inside(indexed, assets))
            throw std::runtime_error("Profile is outside the workspace.");
        package = indexed.parent_path();
    }
    package = fs::canonical(package);
    const auto folder = package / L"images" / L"decorations";
    if (!fs::exists(folder))
        return {};
    const auto resolved = fs::canonical(folder);
    if (!image_catalog_detail::inside(resolved, package))
        throw std::runtime_error("Decorations folder is outside the game package.");
    std::vector<std::string> images;
    for (const auto &entry : fs::directory_iterator(folder)) {
        const auto name = entry.path().filename();
        if (name.native().empty() || name.native()[0] == L'.' ||
            entry.path().extension() != L".png" || !entry.is_regular_file())
            continue;
        if (fs::canonical(entry.path()).parent_path() != resolved)
            continue;
        const auto utf8 = name.u8string();
        images.push_back("images/decorations/" + std::string(utf8.begin(), utf8.end()));
    }
    std::sort(images.begin(), images.end());
    return images;
}
} // namespace retro_canvas::windows::workshop
