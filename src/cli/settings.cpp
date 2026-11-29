#include "settings.hpp"
#include <fstream>
#include <regex>
namespace fs=std::filesystem;
using companion::Json;
namespace cli {
Json read_settings(const fs::path &settings_file,const fs::path &user_home,bool windows) {
    auto base=user_home/"Documents"/"Retro-Canvas";
    auto retroarch=windows ? user_home/"AppData/Roaming/RetroArch/retroarch.exe" : fs::path("/Applications/RetroArch.app/Contents/MacOS/RetroArch");
    auto cores=windows ? user_home/"AppData/Roaming/RetroArch/cores" : user_home/"Library/Application Support/RetroArch/cores";
    Json result={{"workspace",base.string()},{"layout_projects",(base/"layout-projects").string()},
                 {"test_sessions",(base/"testing").string()},{"screenshots",(base/"screenshots").string()},
                 {"console_host","rgdsplus.local"},{"retroarch",retroarch.string()},{"retroarch_cores",cores.string()}};
    if(!fs::exists(settings_file))return result;
    std::ifstream file(settings_file); if(!file)throw std::runtime_error("Cannot read "+settings_file.string());
    auto stored=Json::parse(file);
    if(!stored.is_object())throw std::runtime_error("Settings must be a JSON object.");
    for(auto it=stored.begin();it!=stored.end();++it) {
        if(!result.contains(it.key()))continue;
        if(!it.value().is_string())throw std::runtime_error("Invalid setting: "+it.key());
        auto value=it.value().get<std::string>();
        if(value.find_first_not_of(" \t\n\r")==std::string::npos || value.find_first_of("\n\r")!=std::string::npos || value.find('\0')!=std::string::npos)
            throw std::runtime_error("Invalid setting: "+it.key());
        if(it.key()=="console_host") {
            if(value.front()=='-' || !std::regex_match(value,std::regex("[A-Za-z0-9_@.:-]+")))throw std::runtime_error("Invalid setting: console_host");
        } else if(!fs::path(value).is_absolute()) throw std::runtime_error("Setting must be an absolute path: "+it.key());
        result[it.key()]=value;
    }
    return result;
}
}
