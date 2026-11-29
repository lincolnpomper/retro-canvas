#include "rom.hpp"
#include "sha1.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>
namespace fs=std::filesystem;
using companion::Json;
namespace cli {
Json identify_rom(const fs::path &workspace, const fs::path &rom, const std::string &expected) {
    if (!fs::is_regular_file(rom)) throw std::runtime_error("Provide an extracted ROM file.");
    auto hash=sha1_file(rom);
    std::ifstream file(workspace/"profile/index.json");
    if (!file) throw std::runtime_error("Cannot read game index.");
    Json index=Json::parse(file);
    if (!index.at("profiles").is_object()) throw std::runtime_error("Invalid game index.");
    if (!expected.empty() && !index.at("profiles").contains(expected)) throw std::runtime_error("Selected game is not registered: " + expected);
    Json matches=Json::array();
    for (auto it=index.at("profiles").begin();it!=index.at("profiles").end();++it) {
        auto layout=companion::resolve_layout(workspace/"profile",it.key());
        auto path=layout.parent_path()/"profile.json";
        if (!fs::is_regular_file(path)) continue;
        std::ifstream in(path); Json profile=Json::parse(in);
        if (profile.value("id",std::string())!=it.key()) throw std::runtime_error("Game profile ID does not match index: " + path.string());
        if (!profile.contains("sha1")) continue;
        if (!profile.at("sha1").is_string()) throw std::runtime_error("Invalid SHA-1 in " + path.string());
        auto candidate=profile.at("sha1").get<std::string>();
        if (!std::regex_match(candidate,std::regex("[0-9a-fA-F]{40}"))) throw std::runtime_error("Invalid SHA-1 in " + path.string());
        std::transform(candidate.begin(),candidate.end(),candidate.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        if (candidate==hash) matches.push_back({{"id",it.key()},{"title",profile.value("title",it.key())},{"has_interpreter",profile.contains("interpreter")}});
    }
    if (matches.size()>1) throw std::runtime_error("ROM SHA-1 matches multiple profiles; cannot choose safely.");
    bool matched=!matches.empty() && (expected.empty() || matches[0].at("id")==expected);
    Json result={{"sha1",hash},{"matched",matched},{"expected",expected}};
    if (!matches.empty()) result["game"]=matches[0];
    return result;
}
}
