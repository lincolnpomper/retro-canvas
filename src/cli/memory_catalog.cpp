#include "memory_catalog.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>
namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace cli {
std::string memory_catalog(const fs::path &workspace) {
    const auto root = workspace / "profile";
    if (!fs::is_directory(root))
        throw std::runtime_error("Profile directory is missing: " + root.string());
    std::vector<fs::path> profiles;
    for (const auto &system : fs::directory_iterator(root)) {
        if (!system.is_directory())
            continue;
        for (const auto &game : fs::directory_iterator(system.path())) {
            if (game.is_directory() && fs::is_regular_file(game.path() / "profile.json"))
                profiles.push_back(game.path() / "profile.json");
        }
    }
    std::sort(profiles.begin(), profiles.end());
    std::ostringstream out;
    out << "# Memory catalog — US profiles\n\n"
           "Data documented in public sources. Fusion was read during gameplay and map screens in "
           "RetroArch on Mac. FE8 has an initial selected-unit HP observation; other fields and "
           "transitions need validation. Zero Mission gameplay validation is pending.\n"
           "Addresses are on the GBA bus, not RetroAchievements offsets.\n\n";
    for (const auto &path : profiles) {
        std::ifstream input(path);
        if (!input)
            throw std::runtime_error("Cannot read " + path.string());
        auto profile = Json::parse(input);
        if (profile.value("design_only", false) || profile.value("system", std::string()) == "snes")
            continue;
        auto id = profile.at("id").get<std::string>();
        if (id != "gba-metroid-fusion" && id != "gba-metroid-zero-mission" &&
            id != "gba-fire-emblem-sacred-stones")
            throw std::runtime_error("No memory catalog format configured for " + id + " (" +
                                     path.string() + ")");
        out << "## " << profile.at("title").get<std::string>() << "\n\nROM: `"
            << profile.at("code").get<std::string>() << "`, revision "
            << profile.at("revision").get<int>() << "; SHA1 `"
            << profile.at("sha1").get<std::string>() << "`, CRC32 `"
            << profile.at("crc32").get<std::string>() << "`.\n\n";
        out << "Source: " << profile.at("source").at("url").get<std::string>() << " — revision `"
            << profile.at("source").at("revision").get<std::string>() << "`.\n\n";
        if (id == "gba-metroid-fusion" || id == "gba-metroid-zero-mission") {
            out << "Gameplay: mode " << profile.at("gameplay_mode").get<int>() << ", submode "
                << profile.at("gameplay_submode").get<int>() << "; map: mode "
                << profile.at("map_mode").get<int>()
                << ".\n\n"
                   "| Field | Address | Bytes | Symbol |\n|---|---|---:|---|\n";
            for (auto it = profile.at("fields").begin(); it != profile.at("fields").end(); ++it)
                out << "| " << it.key() << " | `" << it.value().at("address").get<std::string>()
                    << "` | " << it.value().at("size").get<int>() << " | `"
                    << it.value().at("symbol").get<std::string>() << "` |\n";
            out << "\nCoordinates are internal game units, not panel pixels. Equipment and map "
                   "flags are still shown in hexadecimal.\n\n";
        } else {
            out << "Active unit pointer: `" << profile.at("active_unit_pointer").get<std::string>()
                << "` (`gActiveUnit`).\n"
                   "Experimental profile: the active unit may remain referenced after deselection. "
                   "A selected allied unit and its hidden/action state are required; lifecycle "
                   "behavior still needs validation.\n"
                   "It is not necessarily the unit under the cursor.\n\n| Unit field | Offset | "
                   "Bytes |\n|---|---:|---:|\n";
            for (auto it = profile.at("unit_fields").begin(); it != profile.at("unit_fields").end();
                 ++it)
                out << "| " << it.key() << " | `+0x" << std::hex << std::setw(2)
                    << std::setfill('0') << it.value().at("offset").get<int>() << std::dec << "` | "
                    << it.value().at("size").get<int>() << " |\n";
            out << "\nItems: five u16 values from `+0x1e` to `+0x26`; low byte = ID, high byte = "
                   "raw uses.\n"
                   "Status: low nibble = condition, high nibble = duration. Unit/class identity "
                   "comes from byte `+4` of the ROM structures pointed to by `+0`/`+4` in the "
                   "unit.\n"
                   "Names, icons, and interpretation of unbreakable items still require ROM "
                   "tables; do not present raw uses as a universal durability rule.\n\n"
                   "Additional fields in `include/types.h`, `struct PlaySt`: gold `+0x08`, chapter "
                   "`+0x0e`, faction `+0x0f`, turn u16 `+0x10`, cursor `+0x12/+0x13`, weather "
                   "`+0x15`.\n"
                   "The PlaySt base address has not been verified; these fields are candidates and "
                   "are NOT read by the profile.\n\n";
        }
    }
    out << "## Consistency limits\n\n"
           "UDP does not provide an atomic snapshot. Metroid compares mode/submode/area/room "
           "before and after; FE8 compares the unit pointer and identity. Changes to these guards "
           "invalidate the sample.\n"
           "Counters and other fields can still change between requests; matching guards do not "
           "prove atomicity. No partial sample is published after a failure.\n"
           "CRC and header identify the running ROM; the launcher also requires SHA1 when "
           "selecting a profile. CRC alone is not cryptographic proof.\n";
    return out.str();
}
} // namespace cli
