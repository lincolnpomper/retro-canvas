#include "scaffold.hpp"
#include "companion.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <regex>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
Json read(const fs::path &path) {
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error("Cannot read " + path.string());
    return Json::parse(input);
}

void write(const fs::path &path, const std::string &contents) {
    std::ofstream output(path, std::ios::binary);
    if (!output || !(output << contents) || !(output.flush()))
        throw std::runtime_error("Cannot write " + path.string());
}

void write_new(const fs::path &path, const std::string &contents) {
#ifdef _WIN32
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot create new file " + path.string());
    size_t offset = 0;
    bool ok = true;
    while (offset < contents.size()) {
        DWORD n = 0;
        auto remaining =
            static_cast<DWORD>(std::min<size_t>(contents.size() - offset, 1024 * 1024));
        if (!WriteFile(file, contents.data() + offset, remaining, &n, nullptr) || !n) {
            ok = false;
            break;
        }
        offset += n;
    }
    if (!CloseHandle(file))
        ok = false;
#else
    int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (file < 0)
        throw std::runtime_error("Cannot create new file " + path.string());
    size_t offset = 0;
    bool ok = true;
    while (offset < contents.size()) {
        auto n = ::write(file, contents.data() + offset, contents.size() - offset);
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
        throw std::runtime_error("Cannot write new file " + path.string());
    }
}

void replace(const fs::path &from, const fs::path &to) {
#ifdef _WIN32
    if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot update game index (Windows error " +
                                 std::to_string(GetLastError()) + ")");
#else
    fs::rename(from, to);
#endif
}

std::string upper(std::string input) {
    std::transform(input.begin(), input.end(), input.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return input;
}

struct Lock {
    fs::path path;

    explicit Lock(fs::path p) : path(std::move(p)) {
        if (!fs::create_directory(path))
            throw std::runtime_error("Another scaffold operation is running: " + path.string());
    }

    ~Lock() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};
} // namespace

void scaffold(const fs::path &workspace, const std::string &game, const std::string &system,
              const std::string &title, std::string initials) {
    if (!std::regex_match(game, std::regex("[a-z0-9]+(-[a-z0-9]+)*")))
        throw std::runtime_error("Game ID must use lowercase letters, digits and single hyphens.");
    if (!std::regex_match(system, std::regex("[a-z0-9]+")))
        throw std::runtime_error("System must use lowercase letters and digits.");
    if (title.empty() || title.find_first_not_of(" \t") == std::string::npos ||
        title.find_first_of("\r\n{}") != std::string::npos)
        throw std::runtime_error("Title must be nonempty, fit on one line and not contain braces.");
    if (!std::regex_match(initials, std::regex("[A-Za-z]{2,3}")))
        throw std::runtime_error("Initials must contain two or three letters.");
    initials = upper(initials);
    auto assets = workspace / "profile", index_path = assets / "index.json";
    if (!fs::is_regular_file(index_path))
        throw std::runtime_error("Workspace has no game index: " + index_path.string());
    Lock lock(assets / ".retro-canvas-scaffold.lock");
    auto index = read(index_path);
    if (!index.contains("profiles") || !index.at("profiles").is_object())
        throw std::runtime_error("Invalid game index.");
    auto legacy = index.value("initials", Json::object());
    if (!legacy.is_object())
        throw std::runtime_error("Invalid initials in game index.");
    const auto id = system + "-" + game;
    auto package = assets / system / game,
         sample = companion::workspace_sample_data_directory(workspace) / system / (id + ".json");
    if (index.at("profiles").contains(id) || fs::exists(package) || fs::exists(sample))
        throw std::runtime_error(
            "Game, asset directory or sample already exists; nothing was overwritten.");
    for (auto it = index.at("profiles").begin(); it != index.at("profiles").end(); ++it) {
        fs::path layout = it.value().get<std::string>();
        if (layout.is_absolute() || std::find(layout.begin(), layout.end(), "..") != layout.end())
            throw std::runtime_error("Invalid game path in index.");
        auto profile_path = assets / layout.parent_path() / "profile.json";
        auto profile = fs::is_regular_file(profile_path) ? read(profile_path) : Json::object();
        std::string badge;
        if (profile.contains("initials"))
            badge = profile.at("initials").get<std::string>();
        else if (legacy.contains(it.key()))
            badge = legacy.at(it.key()).get<std::string>();
        if (badge.empty()) {
            auto name = it.key();
            auto pos = name.find('-');
            for (int count = 0; pos != std::string::npos && count < 2; ++count) {
                ++pos;
                if (pos < name.size())
                    badge += name[pos];
                pos = name.find('-', pos);
            }
        }
        if (upper(badge) == initials)
            throw std::runtime_error("Initials already in use: " + initials);
    }
    Json profile = {{"id", id}, {"title", title}, {"initials", initials}, {"design_only", true}};
    Json catalog = {{"version", 1}, {"profile", id}, {"components", Json::object()}};
    Json layout = {
        {"$schema", "../../component-layout.schema.json"},
        {"profile", id},
        {"width", 320},
        {"height", 240},
        {"background-color", "#090E16"},
        {"images", Json::array()},
        {"components", Json::array()},
        {"texts", Json::array({{{"text", title}, {"x", 8}, {"y", 8}, {"color", "#41DCE6"}}})},
        {"containers", Json::array()}};
    Json simulated = {
        {"version", 1}, {"profile", id}, {"title", title}, {"values", {{"placeholder", 0}}}};
    const std::string readme =
        "# Component catalog\n\nThis package is a simulated design scaffold; it has no game memory "
        "support yet.\n\nThe layout contains a title in `texts`. No dynamic components are "
        "available yet.\n\nAdditional game fields require a developer to implement and validate a "
        "profile. Use `images` in the layout for decorative PNGs.\n\nSee [the component "
        "guide](../../../docs/COMPONENTS.md).\n";
    bool package_created = false, sample_created = false;
    auto temp_index =
        assets / (".scaffold-index-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(package.parent_path());
        if (!fs::create_directory(package))
            throw std::runtime_error("Game directory already exists.");
        package_created = true;
        for (const auto &entry : std::vector<std::pair<std::string, Json>>{
                 {"profile.json", profile}, {"components.json", catalog}, {"layout.json", layout}})
            write(package / entry.first, entry.second.dump(2) + "\n");
        write(package / "components.md", readme);
        fs::create_directories(sample.parent_path());
        write_new(sample, simulated.dump(2) + "\n");
        sample_created = true;
        index["profiles"][id] = (fs::path(system) / game / "layout.json").generic_string();
        write(temp_index, index.dump(2) + "\n");
        replace(temp_index, index_path);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temp_index, ignored);
        if (sample_created)
            fs::remove(sample, ignored);
        if (package_created)
            fs::remove_all(package, ignored);
        throw;
    }
}
} // namespace cli
