#include "validation.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
namespace fs=std::filesystem;
using companion::Json;
namespace {
void write(const fs::path &p,const Json &v) { std::ofstream out(p); out<<v.dump(); if(!out)throw std::runtime_error("Cannot write fixture"); }
}
int main() {
    auto root=fs::temp_directory_path()/("retro-native-validation-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto package=root/"profile/test"; fs::create_directories(package); fs::create_directories(root/"workshop/sample-data");
        fs::copy_file(fs::path(TEST_FIXTURE_DIR)/"green.png",package/"tile.png");
        write(package/"components.json",{{"version",1},{"profile","layout-test"},{"components",{{"one",{{"type","image"},{"file","tile.png"}}},{"two",{{"type","image"},{"file","tile.png"}}}}}});
        Json scenarios; std::ifstream(fs::path(TEST_FIXTURE_DIR)/"layout-scenarios.json")>>scenarios;
        auto layout=package/"layout.json";
        for (const auto &scenario:scenarios) {
            write(layout,scenario.at("layout")); Json report; bool rejected=false;
            try { report=cli::validate_layout(root,layout); } catch(const std::exception &) { rejected=true; }
            auto expected=scenario.at("issues");
            if(scenario.at("reject").get<bool>() && expected.empty()) {
                if(!rejected)throw std::runtime_error("invalid layout accepted: "+scenario.at("name").get<std::string>());
                continue;
            }
            if(rejected)throw std::runtime_error("unexpected validation failure: "+scenario.at("name").get<std::string>());
            std::set<std::string> kinds;
            for(const auto &issue:report.at("issues"))kinds.insert(issue.at("kind").get<std::string>());
            if(Json(kinds)!=expected)throw std::runtime_error("unexpected issue types: "+scenario.at("name").get<std::string>());
            if(scenario.at("name")=="decorative-image-overlap" && report.at("allowed_overlaps").size()!=1)throw std::runtime_error("decorative overlap not allowed");
        }
        write(layout,{{"profile","layout-test"},{"width",64},{"height",64},{"components",Json::array({{{"name","one"}}})}});
        { std::fstream file(package/"tile.png",std::ios::in|std::ios::out|std::ios::binary); file.seekg(-1,std::ios::end); char c=0; file.get(c); file.seekp(-1,std::ios::end); file.put(static_cast<char>(c^1)); }
        bool rejected=false; try {cli::validate_layout(root,layout);} catch(const std::exception &){rejected=true;}
        if(!rejected)throw std::runtime_error("corrupted PNG accepted");
        fs::remove_all(root); std::cout<<"PASS: native geometry, overlap, bounds and PNG validation\n"; return 0;
    } catch(const std::exception &e) {std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
