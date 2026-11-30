#include "settings.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using companion::Json;
int main() {
    auto root=fs::temp_directory_path()/("retro-settings-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root); auto path=root/"settings.json";
        auto settings=cli::read_settings(path,root,false);
        if(settings.at("workspace")!=(root/"Documents"/"Retro-Canvas").string())throw std::runtime_error("incorrect workspace default");
        auto screenshots=(root/"screen captures").string();
        {std::ofstream out(path); out<<Json{{"screenshots",screenshots},{"console_host","user@console.local"},{"ignored",123}};}
        settings=cli::read_settings(path,root,false);
        if(settings.at("screenshots")!=screenshots || settings.at("console_host")!="user@console.local" || settings.contains("ignored"))throw std::runtime_error("settings override failed");
        for(const auto &bad:std::vector<Json>{Json{{"workspace","relative"}},Json{{"console_host","-bad"}},Json{{"screenshots",3}},Json{{"workspace","\n"}},Json::array()}) {
            {std::ofstream out(path);out<<bad;}
            bool rejected=false;try{cli::read_settings(path,root,false);}catch(const std::exception &){rejected=true;}
            if(!rejected)throw std::runtime_error("invalid settings accepted");
        }
        {std::ofstream out(path);out<<"{broken";}
        bool rejected=false;try{cli::read_settings(path,root,false);}catch(const std::exception &){rejected=true;}
        if(!rejected)throw std::runtime_error("malformed settings accepted");
        fs::remove_all(root);std::cout<<"PASS: native settings defaults, overrides and validation\n";return 0;
    } catch(const std::exception &e) {std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
