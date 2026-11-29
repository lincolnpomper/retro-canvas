#include "validation.hpp"
#include <algorithm>
#include <array>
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
    if (!in) throw std::runtime_error("Cannot read " + path.string());
    return Json::parse(in);
}
void keys(const Json &v, const std::set<std::string> &allowed) {
    if (!v.is_object()) throw std::runtime_error("expected an object");
    for (auto it = v.begin(); it != v.end(); ++it)
        if (!allowed.count(it.key())) throw std::runtime_error("unknown property: " + it.key());
}
int integer(const Json &v, int low, int high, const std::string &name) {
    if (!v.is_number_integer()) throw std::runtime_error(name + " must be an integer");
    auto n = v.get<int64_t>();
    if (n < low || n > high) throw std::runtime_error(name + " outside allowed range");
    return static_cast<int>(n);
}
int coordinate(const Json &j, const char *name, int high) {
    return j.contains(name) ? integer(j.at(name), 0, high, name) : 0;
}
uint32_t be32(const std::vector<unsigned char> &b, size_t i) {
    return (uint32_t(b[i]) << 24) | (uint32_t(b[i+1]) << 16) | (uint32_t(b[i+2]) << 8) | b[i+3];
}
uint32_t crc32(const unsigned char *data, size_t count) {
    uint32_t crc = 0xffffffffU;
    for (size_t i = 0; i < count; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
    }
    return crc ^ 0xffffffffU;
}
std::pair<int,int> png(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot read PNG " + path.string());
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(in)), {});
    const unsigned char magic[] = {137,80,78,71,13,10,26,10};
    if (b.size() < 8 || !std::equal(magic, magic+8, b.begin())) throw std::runtime_error("Invalid PNG signature: " + path.string());
    size_t at = 8; int w = 0, h = 0; bool ended = false;
    while (at < b.size()) {
        if (b.size() - at < 12) throw std::runtime_error("Truncated PNG: " + path.string());
        auto len = size_t(be32(b, at));
        if (len > b.size() - at - 12) throw std::runtime_error("Truncated PNG data: " + path.string());
        std::string type(reinterpret_cast<const char*>(&b[at+4]), 4);
        if (crc32(&b[at+4], len+4) != be32(b, at+8+len)) throw std::runtime_error("PNG CRC mismatch: " + path.string());
        if (at == 8) {
            if (type != "IHDR" || len != 13) throw std::runtime_error("PNG missing IHDR: " + path.string());
            auto x = be32(b, at+8), y = be32(b, at+12);
            if (!x || !y || x > 4096 || y > 4096) throw std::runtime_error("Invalid PNG dimensions: " + path.string());
            w = static_cast<int>(x); h = static_cast<int>(y);
        }
        at += len + 12;
        if (type == "IEND") { ended = true; break; }
    }
    if (!w || !ended) throw std::runtime_error("Incomplete PNG: " + path.string());
    return {w,h};
}
fs::path local_png(const fs::path &folder, const std::string &name) {
    fs::path rel(name);
    if (rel.empty() || rel.is_absolute() || rel.extension() != ".png" || std::find(rel.begin(), rel.end(), "..") != rel.end())
        throw std::runtime_error("PNG must stay inside its package: " + name);
    auto root = fs::canonical(folder), file = fs::canonical(root / rel), relative = file.lexically_relative(root);
    if (relative.empty() || *relative.begin() == ".." || !fs::is_regular_file(file)) throw std::runtime_error("PNG outside package: " + name);
    return file;
}
const std::map<std::string,int> limits = {{"energy",2099},{"max_energy",2099},{"missiles",999},{"max_missiles",999},{"supers",255},{"max_supers",255},{"power_bombs",255},{"max_power_bombs",255},{"reserve_energy",400},{"max_reserve_energy",400},{"area",255},{"room",65535},{"hours",999},{"minutes",59},{"seconds",59},{"lives",99},{"coins",99},{"score",999999},{"time",999},{"dragon_coins",255},{"powerup",3},{"item_box",4},{"level",255},{"equipped_items",65535},{"equipped_beams",65535}};
size_t characters(const std::string &text) {
    return static_cast<size_t>(std::count_if(text.begin(), text.end(), [](unsigned char c) { return (c & 0xc0U) != 0x80U; }));
}
std::string value_text(const Json &v, const std::string &format) {
    if (format.empty()) {
        if (v.is_string()) return v.get<std::string>();
        if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
        throw std::runtime_error("invalid text value");
    }
    if (!v.is_number_integer()) throw std::runtime_error("numeric text format requires an integer");
    std::ostringstream out;
    auto number = v.get<int64_t>();
    auto magnitude = number < 0 ? uint64_t(-(number + 1)) + 1 : static_cast<uint64_t>(number);
    if (number < 0) out << '-';
    if (format == "hex4") out << std::uppercase << std::hex << std::setfill('0') << std::setw(number < 0 ? 3 : 4) << magnitude;
    else if (format == "02") out << std::setfill('0') << std::setw(number < 0 ? 1 : 2) << magnitude;
    else throw std::runtime_error("unsupported text format: " + format);
    return out.str();
}
int rendered_width(const std::string &pattern, const Json &workshop, bool maximum) {
    Json values = workshop.at("values");
    if (maximum) for (auto &[name, limit] : limits) if (values.contains(name)) values[name] = limit;
    values["title"] = workshop.at("title").get<std::string>() + " - SIMULATED";
    values["state"] = "DISCONNECTED";
    auto error = workshop.value("error", std::string());
    values["error"] = characters(error) > 20 ? error : "WAITING FOR GAMEPLAY";
    std::string text;
    for (size_t i = 0; i < pattern.size();) {
        if (pattern[i] != '{') { text += pattern[i++]; continue; }
        auto end = pattern.find('}', i+1);
        if (end == std::string::npos) throw std::runtime_error("unclosed text binding");
        auto token = pattern.substr(i+1, end-i-1);
        auto sep = token.find(':');
        auto key = token.substr(0,sep), fmt = sep == std::string::npos ? "" : token.substr(sep+1);
        text += value_text(values.at(key), fmt); i = end+1;
    }
    return std::max(1, static_cast<int>(characters(text)) * 4 - 1);
}
struct Box {
    std::string name, visibility, filename;
    int x, y, w, h;
    std::map<std::string,int64_t> when;
    bool decorative;
    Json json() const { return {{"component",name},{"x",x},{"y",y},{"width",w},{"height",h},{"when",when},{"visible",visibility},{"file",filename},{"decorative",decorative}}; }
};
struct Placement { std::string name, image; int x,y; bool decorative; Json text; };
Json array(const Json &obj, const std::string &name) {
    auto values = obj.value(name, Json::array());
    if (!values.is_array() || values.size() > 256) throw std::runtime_error(name + " must be an array of at most 256 entries");
    return values;
}
Json sample_for(const fs::path &samples, const std::string &profile) {
    const auto name = profile + ".json";
    std::vector<fs::path> matches;
    if (fs::is_regular_file(samples/name)) matches.push_back(samples/name);
    for (const auto &entry : fs::directory_iterator(samples)) if (entry.is_directory() && fs::is_regular_file(entry.path()/name)) matches.push_back(entry.path()/name);
    if (matches.size() != 1) throw std::runtime_error("sample data missing or ambiguous: " + profile);
    return read(matches.front());
}
bool simultaneous(const Box &a, const Box &b) {
    if ((a.visibility == "data" && b.visibility == "empty") || (a.visibility == "empty" && b.visibility == "data")) return false;
    if ((!a.when.empty() && b.visibility == "empty") || (!b.when.empty() && a.visibility == "empty")) return false;
    for (const auto &[key,value] : a.when) { auto it = b.when.find(key); if (it != b.when.end() && it->second != value) return false; }
    return true;
}
} // namespace

Json validate_layout(const fs::path &workspace, const fs::path &path) {
    auto layout = read(path);
    keys(layout, {"$schema","profile","width","height","background-color","background-image","images","components","texts","containers"});
    auto profile = layout.at("profile").get<std::string>();
    if (profile.empty()) throw std::runtime_error("profile must be nonempty");
    int width = integer(layout.at("width"), 1, 320, "width"), height = integer(layout.at("height"), 1, 240, "height");
    auto color = layout.value("background-color", std::string("#000000"));
    if (!std::regex_match(color,std::regex("#[0-9A-Fa-f]{6}([0-9A-Fa-f]{2})?"))) throw std::runtime_error("invalid background color");
    fs::path assets = workspace/"profile", package = path.parent_path();
    bool needs_package = !array(layout,"images").empty() || !array(layout,"components").empty() || layout.contains("background-image");
    for (const auto &container : array(layout,"containers")) {
        if (container.is_object() && (!array(container,"images").empty() || !array(container,"components").empty())) needs_package = true;
    }
    if (!fs::exists(package/"components.json") && needs_package) {
        auto index = read(assets/"index.json");
        auto relative = fs::path(index.at("profiles").at(profile).get<std::string>());
        if (relative.is_absolute() || std::find(relative.begin(), relative.end(), "..") != relative.end()) throw std::runtime_error("Invalid profile path");
        auto root = fs::canonical(assets), target = fs::canonical(root/relative);
        auto rel = target.lexically_relative(root);
        if (rel.empty() || *rel.begin() == "..") throw std::runtime_error("layout outside profile directory");
        package = target.parent_path();
    }
    if (layout.contains("background-image")) {
        auto file = layout.at("background-image").get<std::string>();
        auto folder = fs::exists(path.parent_path()/file) ? path.parent_path() : package;
        if (png(local_png(folder,file)) != std::make_pair(width,height)) throw std::runtime_error("background-image PNG must match canvas dimensions");
    }
    Json catalog = fs::exists(package/"components.json") ? read(package/"components.json") : Json{{"components",Json::object()}};
    if (catalog.contains("profile") && catalog.at("profile") != profile) throw std::runtime_error("layout and catalog profile mismatch");
    for (const auto &definition : catalog.at("components")) if (definition.value("type",std::string()) == "text" && definition.value("text",std::string()).find('{') == std::string::npos) throw std::runtime_error("fixed text belongs in layout texts");
    std::vector<Placement> places; unsigned image_id = 0, text_id = 0;
    auto append = [&](const Json &owner, int px, int py) {
        for (const auto &entry : array(owner,"images")) {
            keys(entry,{"image","x","y","align"});
            auto file = entry.at("image").get<std::string>();
            if (file.empty()) throw std::runtime_error("image must be nonempty");
            int x = px+coordinate(entry,"x",319), y = py+coordinate(entry,"y",239);
            if (entry.contains("align")) {
                auto align = entry.at("align").get<std::string>();
                if (align != "horizontal" && align != "vertical" && align != "both") throw std::runtime_error("invalid image alignment");
                bool horizontal = align != "vertical", vertical = align != "horizontal";
                if ((horizontal && entry.contains("x")) || (vertical && entry.contains("y"))) throw std::runtime_error("image coordinate conflicts with alignment");
                auto size = png(local_png(package,file));
                if (size.first > width || size.second > height) throw std::runtime_error("aligned image exceeds canvas");
                if (horizontal) x = (width-size.first)/2;
                if (vertical) y = (height-size.second)/2;
            }
            places.push_back({"__image_"+std::to_string(image_id++),file,x,y,true,{}});
        }
        for (const auto &entry : array(owner,"components")) {
            keys(entry,{"name","x","y"}); auto name=entry.at("name").get<std::string>();
            if (name.empty()) throw std::runtime_error("component name must be nonempty");
            places.push_back({name,"",px+coordinate(entry,"x",319),py+coordinate(entry,"y",239),false,{}});
        }
        for (const auto &entry : array(owner,"texts")) {
            keys(entry,{"text","x","y","color","visible"}); auto text = entry.at("text").get<std::string>();
            if (text.find_first_of("{}") != std::string::npos) throw std::runtime_error("layout texts must be fixed");
            auto c = entry.value("color",std::string("#FFFFFF"));
            if (!std::regex_match(c,std::regex("#[0-9A-Fa-f]{6}([0-9A-Fa-f]{2})?"))) throw std::runtime_error("invalid text color");
            auto definition=entry; definition["type"]="text";
            places.push_back({"__text_"+std::to_string(text_id++),"",px+coordinate(entry,"x",319),py+coordinate(entry,"y",239),false,definition});
        }
    };
    append(layout,0,0);
    for (const auto &container : array(layout,"containers")) {
        keys(container,{"x","y","images","components","texts"}); append(container,coordinate(container,"x",319),coordinate(container,"y",239));
    }
    if (places.size() > 256) throw std::runtime_error("layout exceeds 256 components");
    std::set<std::string> seen; std::vector<Box> boxes; Json sample;
    for (const auto &p : places) {
        if (!seen.insert(p.name).second) throw std::runtime_error("duplicate component: " + p.name);
        auto def = p.decorative ? Json{{"type","image"},{"file",p.image},{"visible","always"}} : (!p.text.is_null() && !p.text.empty() ? p.text : catalog.at("components").at(p.name));
        auto type=def.at("type").get<std::string>();
        auto visibility=def.value("visible",(type=="image_bar" || type=="state_image") ? std::string("data") : std::string("always"));
        if (visibility!="always" && visibility!="data" && visibility!="empty") throw std::runtime_error("invalid visibility");
        std::map<std::string,int64_t> condition;
        if (def.contains("when")) condition[def.at("when").at("field").get<std::string>()] = def.at("when").at("equals").get<int64_t>();
        auto add = [&](int w,int h,const std::map<std::string,int64_t> &when,const std::string &filename) { boxes.push_back({p.name,visibility,filename,p.x,p.y,w,h,when,p.decorative}); };
        if (type == "text") {
            if (sample.is_null()) sample = sample_for(workspace/"workshop/sample-data",profile);
            auto font = png(assets/"shared/font.png");
            if (font != std::make_pair(164,5)) throw std::runtime_error("shared font must keep fixed 4x5 cell grid");
            auto text=def.at("text").get<std::string>();
            add(std::max(rendered_width(text,sample,false),rendered_width(text,sample,true)),5,condition,"shared/font.png");
        } else if (type == "state_image") {
            auto field=def.at("field").get<std::string>();
            for (auto it=def.at("states").begin();it!=def.at("states").end();++it) {
                size_t used=0; auto value=std::stoll(it.key(),&used); if (used!=it.key().size()) throw std::runtime_error("invalid state value");
                if (condition.count(field) && condition.at(field)!=value) continue;
                auto file=it.value().get<std::string>(); auto size=png(local_png(package,file)); auto when=condition; when[field]=value; add(size.first,size.second,when,file);
            }
        } else if (type == "image" || type == "image_bar") {
            auto file=def.at("file").get<std::string>(); auto size=png(local_png(package,file));
            if (type=="image_bar" && png(local_png(package,def.at("empty_file").get<std::string>())) != size) throw std::runtime_error("bar PNGs must have identical dimensions");
            add(size.first,size.second,condition,file);
        } else throw std::runtime_error("unknown component type: " + type);
    }
    Json issues=Json::array(), allowed=Json::array();
    for (const auto &b : boxes) if (b.x < 0 || b.y < 0 || b.x+b.w > width || b.y+b.h > height) issues.push_back({{"kind","outside_canvas"},{"component",b.name},{"box",b.json()}});
    std::set<std::pair<std::string,std::string>> reported;
    for (size_t i=0;i<boxes.size();++i) for (size_t j=i+1;j<boxes.size();++j) {
        const auto &a=boxes[i], &b=boxes[j]; auto pair=std::minmax(a.name,b.name);
        if (a.name==b.name || reported.count(pair) || !simultaneous(a,b)) continue;
        int left=std::max(a.x,b.x), top=std::max(a.y,b.y), right=std::min(a.x+a.w,b.x+b.w), bottom=std::min(a.y+a.h,b.y+b.h);
        if (right<=left || bottom<=top) continue;
        reported.insert(pair);
        Json overlap={{"kind","overlap"},{"components",Json::array({pair.first,pair.second})},{"intersection",Json::array({left,top,right-left,bottom-top})},{"boxes",Json::array({a.json(),b.json()})}};
        if (a.decorative || b.decorative || (pair.first=="reserve.box" && pair.second=="reserve.item")) allowed.push_back(overlap); else issues.push_back(overlap);
    }
    return {{"layout",path.string()},{"canvas",Json::array({width,height})},{"screen",Json::array({320,240})},{"canvas_origin",Json::array({(320-width)/2,(240-height)/2})},{"components",seen.size()},{"issues",issues},{"allowed_overlaps",allowed}};
}
} // namespace cli
