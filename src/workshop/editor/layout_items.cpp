#include "layout_items.hpp"
#include <cctype>
#include <charconv>

namespace companion::workshop::editor {
namespace {
std::string string_value(const JsonValue &value, const char *key) {
    auto item = value.find(key);
    return item && item->kind == JsonValue::Kind::string ? item->scalar : std::string{};
}

std::string image_name(std::string value) {
    if (value.size() >= 4) {
        auto suffix = value.substr(value.size() - 4);
        for (auto &c : suffix)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (suffix == ".png")
            value.resize(value.size() - 4);
    }
    return value;
}

int integer_value(const JsonValue &value, const char *key) {
    auto item = value.find(key);
    if (!item || item->kind != JsonValue::Kind::number)
        return 0;
    int out = 0;
    const auto &str = item->scalar;
    auto result = std::from_chars(str.data(), str.data() + str.size(), out);
    return result.ec == std::errc{} && result.ptr == str.data() + str.size() ? out : 0;
}
} // namespace

std::vector<LayoutItem> layout_items(const LayoutDocument &document, ItemList list) {
    std::vector<LayoutItem> result;
    const char *key = list == ItemList::components ? "components"
                      : list == ItemList::texts    ? "texts"
                                                   : "images";
    auto collect = [&](const JsonValue &owner, std::optional<size_t> container) {
        auto array = owner.find(key);
        if (!array || array->kind != JsonValue::Kind::array)
            return;
        for (size_t i = 0; i < array->items.size(); ++i) {
            const auto &item = array->items[i];
            auto value = list == ItemList::components ? string_value(item, "name")
                         : list == ItemList::texts    ? string_value(item, "text")
                                                      : image_name(string_value(item, "image"));
            auto name = string_value(item, "name");
            const auto nameField = item.find("name");
            if (list != ItemList::components &&
                (!nameField || nameField->kind != JsonValue::Kind::string))
                name = std::string(list == ItemList::texts ? "text" : "image") +
                       (container ? "Group" + std::to_string(*container + 1) + "Item" : "") +
                       std::to_string(i + 1);
            auto align = string_value(item, "align");
            result.push_back({{list, i, container},
                              std::move(name),
                              std::move(value),
                              integer_value(item, "x"),
                              integer_value(item, "y"),
                              align != "horizontal" && align != "both",
                              align != "vertical" && align != "both"});
        }
    };
    collect(document.root(), {});
    auto containers = document.root().find("containers");
    if (containers && containers->kind == JsonValue::Kind::array)
        for (size_t i = 0; i < containers->items.size(); ++i)
            collect(containers->items[i], i);
    return result;
}

std::string compact_component_name(const std::string &name) {
    std::string out;
    bool wordStart = true, firstWord = true;
    for (unsigned char c : name) {
        if (c < 128 && !std::isalnum(c)) {
            wordStart = true;
            continue;
        }
        if (wordStart && c < 128)
            c = static_cast<unsigned char>(firstWord ? std::tolower(c) : std::toupper(c));
        out.push_back(static_cast<char>(c));
        wordStart = false;
        firstWord = false;
    }
    return out;
}
} // namespace companion::workshop::editor
