#include "memory_import.hpp"
#include <fstream>
#include <iomanip>
#include <regex>
#include <set>
#include <sstream>
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
Json read(const fs::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("Cannot read " + path.string());
    return Json::parse(in);
}

std::string first_line(const fs::path &path) {
    std::ifstream in(path);
    std::string line;
    if (!std::getline(in, line))
        throw std::runtime_error("Cannot read Git metadata: " + path.string());
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    return line;
}

std::string revision(const fs::path &source) {
    auto dot = source / ".git";
    fs::path git = dot;
    if (fs::is_regular_file(dot)) {
        auto value = first_line(dot);
        if (value.rfind("gitdir: ", 0) != 0)
            throw std::runtime_error("Invalid Git metadata.");
        git = fs::path(value.substr(8));
        if (git.is_relative())
            git = source / git;
    }
    if (!fs::is_directory(git))
        throw std::runtime_error("Source is not a Git checkout.");
    auto head = first_line(git / "HEAD");
    if (head.rfind("ref: ", 0) == 0) {
        auto ref = head.substr(5);
        fs::path refpath(ref);
        if (ref.rfind("refs/", 0) != 0 || ref.find("..") != std::string::npos ||
            refpath.is_absolute())
            throw std::runtime_error("Invalid Git ref.");
        fs::path common = git;
        if (fs::is_regular_file(git / "commondir")) {
            common = fs::path(first_line(git / "commondir"));
            if (common.is_relative())
                common = git / common;
        }
        if (fs::is_regular_file(git / refpath))
            head = first_line(git / refpath);
        else if (fs::is_regular_file(common / refpath))
            head = first_line(common / refpath);
        else {
            std::ifstream packed(common / "packed-refs");
            std::string line;
            head.clear();
            while (std::getline(packed, line)) {
                if (line.empty() || line[0] == '#' || line[0] == '^')
                    continue;
                auto space = line.find(' ');
                if (space != std::string::npos && line.substr(space + 1) == ref) {
                    head = line.substr(0, space);
                    break;
                }
            }
        }
    }
    if (!std::regex_match(head, std::regex("[a-fA-F0-9]{40}|[a-fA-F0-9]{64}")))
        throw std::runtime_error("Cannot determine source Git revision.");
    return head;
}

const Json &named(const Json &values, const std::string &name) {
    if (!values.is_array())
        throw std::runtime_error("Memory reference file must be an array.");
    for (const auto &value : values)
        if (value.value("name", std::string()) == name)
            return value;
    throw std::runtime_error("Missing memory reference: " + name);
}

std::string address(uint64_t value) {
    if (value > 0xffffffffULL)
        throw std::runtime_error("Memory address is out of range.");
    std::ostringstream out;
    out << "0x" << std::hex << std::setw(8) << std::setfill('0') << value;
    return out.str();
}

int bytes(const std::string &type) {
    if (type == "u8" || type == "s8" || type == "boolu8")
        return 1;
    if (type == "u16" || type == "s16")
        return 2;
    if (type == "u32")
        return 4;
    throw std::runtime_error("Unsupported memory field type: " + type);
}

Json profile_for(const fs::path &workspace, const fs::path &source, const std::string &game,
                 const std::string &commit) {
    bool fusion = game == "mf";
    auto id = fusion ? "gba-metroid-fusion" : "gba-metroid-zero-mission";
    auto folder = fusion ? "metroid-fusion" : "metroid-zero-mission";
    auto profile = read(workspace / "profile/gba" / folder / "profile.json");
    if (profile.at("id") != id)
        throw std::runtime_error("Workspace profile ID mismatch.");
    auto root = source / "json" / game;
    auto ram = read(root / "ram.json"), structs = read(root / "structs.json"),
         types = read(root / "typedefs.json"), enums = read(root / "enums.json");
    Json fields = Json::object();
    auto add = [&](const std::string &key, const std::string &symbol,
                   const std::string &member = std::string()) {
        const auto &entry = named(ram, symbol);
        auto addr = entry.at("addr");
        uint64_t location = addr.is_object() ? addr.at("U").get<uint64_t>() : addr.get<uint64_t>();
        auto type = entry.at("type").get<std::string>();
        Json loc = entry.value("loc", Json());
        if (!member.empty()) {
            auto name = type.rfind("struct ", 0) == 0 ? type.substr(7) : type;
            const auto &structure = named(structs, name),
                       &field = named(structure.at("vars"), member);
            location += field.at("offset").get<uint64_t>();
            type = field.at("type").get<std::string>();
            loc = structure.value("loc", Json());
        }
        int size = 0;
        try {
            size = bytes(type);
        } catch (const std::runtime_error &) {
            size = bytes(named(types, type).at("type").get<std::string>());
        }
        fields[key] = {
            {"address", address(location)},
            {"size", size},
            {"signed", !type.empty() && type[0] == 's'},
            {"symbol", symbol + (member.empty() ? "" : "." + member)},
            {"source_location", loc},
            {"validation",
             std::string("documented; runtime observations tracked separately in profile/gba/") +
                 folder + "/validation.md"}};
    };
    for (const auto &entry :
         std::vector<std::pair<std::string, std::string>>{{"mode", "gMainGameMode"},
                                                          {"submode", "gSubGameMode1"},
                                                          {"area", "gCurrentArea"},
                                                          {"room", "gCurrentRoom"}})
        add(entry.first, entry.second);
    for (const auto &entry :
         std::vector<std::pair<std::string, std::string>>{{"energy", "currentEnergy"},
                                                          {"max_energy", "maxEnergy"},
                                                          {"missiles", "currentMissiles"},
                                                          {"max_missiles", "maxMissiles"},
                                                          {"power_bombs", "currentPowerBombs"},
                                                          {"max_power_bombs", "maxPowerBombs"}})
        add(entry.first, "gEquipment", entry.second);
    for (const auto &entry :
         std::vector<std::pair<std::string, std::string>>{{"x", "xPosition"}, {"y", "yPosition"}})
        add(entry.first, "gSamusData", entry.second);
    for (const auto *member : {"hours", "minutes", "seconds"})
        add(member, "gInGameTimer", member);
    if (fusion) {
        for (const auto *member : {"beamStatus", "weaponsStatus", "suitMiscStatus",
                                   "securityHatchLevel", "downloadedMaps"})
            add(member, "gEquipment", member);
        add("event", "gEventCounter");
    } else {
        for (const auto &entry : std::vector<std::pair<std::string, std::string>>{
                 {"supers", "currentSuperMissiles"},
                 {"max_supers", "maxSuperMissiles"},
                 {"beams", "beamBombs"},
                 {"active_beams", "beamBombsActivation"},
                 {"suit", "suitMisc"},
                 {"active_suit", "suitMiscActivation"},
                 {"maps", "downloadedMapStatus"}})
            add(entry.first, "gEquipment", entry.second);
        add("difficulty", "gDifficulty");
    }
    Json selected = Json::array();
    const std::set<std::string> allowed = {"GameMode",       "GameMode_",     "SubGameMode",
                                           "SubGameMode_",   "Area",          "Area_",
                                           "BeamBombFlags_", "SuitMiscFlags_"};
    for (const auto &item : enums)
        if (allowed.count(item.value("name", std::string())))
            selected.push_back(item);
    profile["gameplay_mode"] = fusion ? 1 : 4;
    profile["gameplay_submode"] = 2;
    profile["map_mode"] = fusion ? 3 : 5;
    profile["source"] = {{"url", "https://github.com/biosp4rk/mf-zm-info"}, {"revision", commit}};
    profile["fields"] = fields;
    profile["enums"] = selected;
    return profile;
}
} // namespace

Json import_memory_maps(const fs::path &workspace, const fs::path &source) {
    auto commit = revision(source);
    Json result = Json::object();
    result["metroid-fusion"] = profile_for(workspace, source, "mf", commit);
    result["metroid-zero-mission"] = profile_for(workspace, source, "zm", commit);
    return result;
}

void write_memory_maps(const Json &profiles, const fs::path &output) {
    if (output.empty())
        throw std::runtime_error("Output folder is invalid.");
    auto destination = fs::absolute(output), parent = destination.parent_path();
    if (!fs::is_directory(parent))
        throw std::runtime_error("Output parent folder does not exist.");
    if (!fs::create_directory(destination))
        throw std::runtime_error("Output folder already exists; nothing was overwritten.");
    std::vector<fs::path> written;
    try {
        for (auto it = profiles.begin(); it != profiles.end(); ++it) {
            if (it.key() != "metroid-fusion" && it.key() != "metroid-zero-mission")
                throw std::runtime_error("Unexpected generated profile name.");
            auto file = destination / (it.key() + ".json");
            written.push_back(file);
            std::ofstream out(file);
            out << it.value().dump(2) << '\n';
            if (!out)
                throw std::runtime_error("Cannot write " + file.string());
        }
    } catch (...) {
        std::error_code ignored;
        for (const auto &file : written)
            fs::remove(file, ignored);
        fs::remove(destination, ignored);
        throw;
    }
}
} // namespace cli
