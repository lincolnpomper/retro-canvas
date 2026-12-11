#include "layout_draft.hpp"
#include "layout_items.hpp"
#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>

namespace companion::workshop::editor {
namespace {
JsonValue *member(JsonValue &value, const char *key) {
    if (value.kind != JsonValue::Kind::object)
        return nullptr;
    for (auto &entry : value.members)
        if (entry.first == key)
            return &entry.second;
    return nullptr;
}

void put(JsonValue &object, const char *key, JsonValue value) {
    if (auto existing = member(object, key))
        *existing = std::move(value);
    else
        object.members.emplace_back(key, std::move(value));
}

void write(const JsonValue &value, std::string &output, int depth) {
    auto indent = [&](int n) { output.append(static_cast<size_t>(n) * 2, ' '); };
    switch (value.kind) {
    case JsonValue::Kind::null:
        output += "null";
        break;
    case JsonValue::Kind::boolean:
        output += value.boolean ? "true" : "false";
        break;
    case JsonValue::Kind::number:
        output += value.scalar;
        break;
    case JsonValue::Kind::string:
        output += nlohmann::json(value.scalar).dump(-1, ' ', false);
        break;
    case JsonValue::Kind::array:
        if (value.items.empty()) {
            output += "[]";
            break;
        }
        output += "[\n";
        for (size_t i = 0; i < value.items.size(); ++i) {
            indent(depth + 1);
            write(value.items[i], output, depth + 1);
            output += i + 1 < value.items.size() ? ",\n" : "\n";
        }
        indent(depth);
        output += ']';
        break;
    case JsonValue::Kind::object:
        if (value.members.empty()) {
            output += "{}";
            break;
        }
        output += "{\n";
        for (size_t i = 0; i < value.members.size(); ++i) {
            indent(depth + 1);
            output += nlohmann::json(value.members[i].first).dump(-1, ' ', false);
            output += ": ";
            write(value.members[i].second, output, depth + 1);
            output += i + 1 < value.members.size() ? ",\n" : "\n";
        }
        indent(depth);
        output += '}';
        break;
    }
}

JsonValue number(int value) {
    JsonValue out;
    out.kind = JsonValue::Kind::number;
    out.scalar = std::to_string(value);
    return out;
}

JsonValue string(const std::string &value) {
    JsonValue out;
    out.kind = JsonValue::Kind::string;
    out.scalar = value;
    return out;
}

std::string image_file(std::string name) {
    auto suffix = name.size() >= 4 ? name.substr(name.size() - 4) : std::string{};
    for (auto &c : suffix)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return suffix == ".png" ? name : name + ".png";
}

bool valid_image(const std::string &name) {
    if (name.empty())
        return false;
    auto base = name;
    auto suffix = base.size() >= 4 ? base.substr(base.size() - 4) : std::string{};
    for (auto &c : suffix)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (suffix == ".png")
        base.resize(base.size() - 4);
    size_t start = 0;
    for (size_t i = 0; i <= base.size(); ++i) {
        if (i < base.size() && base[i] != '/') {
            const auto c = static_cast<unsigned char>(base[i]);
            if (c < 32 || c == '\\' || c == ':')
                return false;
            continue;
        }
        const auto part = base.substr(start, i - start);
        if (part.empty() || part == "." || part == "..")
            return false;
        start = i + 1;
    }
    return true;
}

std::string safe_text(const std::string &value) {
    std::string out;
    size_t characters = 0;
    for (size_t i = 0; i < value.size() && characters < 1024;) {
        unsigned char c = static_cast<unsigned char>(value[i]);
        size_t count = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        count = std::min(count, value.size() - i);
        if (c != '{' && c != '}') {
            out.append(value, i, count);
            ++characters;
        }
        i += count;
    }
    return out;
}
} // namespace

std::string LayoutDraft::serialize() const {
    std::string out;
    write(root_, out, 0);
    return out + '\n';
}

JsonValue *LayoutDraft::list(const ItemSource &source) {
    JsonValue *owner = &root_;
    if (source.container) {
        auto containers = member(root_, "containers");
        if (!containers || containers->kind != JsonValue::Kind::array ||
            *source.container >= containers->items.size())
            return nullptr;
        owner = &containers->items[*source.container];
    }
    const char *key = source.list == ItemList::components ? "components"
                      : source.list == ItemList::texts    ? "texts"
                                                          : "images";
    auto values = member(*owner, key);
    return values && values->kind == JsonValue::Kind::array ? values : nullptr;
}

JsonValue *LayoutDraft::item(const ItemSource &source) {
    auto values = list(source);
    if (!values || source.index >= values->items.size())
        return nullptr;
    auto &entry = values->items[source.index];
    return entry.kind == JsonValue::Kind::object ? &entry : nullptr;
}

bool LayoutDraft::set_position(const ItemSource &source, int x, int y) {
    auto entry = item(source);
    if (!entry)
        return false;
    auto align = member(*entry, "align");
    auto alignment =
        align && align->kind == JsonValue::Kind::string ? align->scalar : std::string{};
    if (alignment != "horizontal" && alignment != "both")
        put(*entry, "x", number(std::clamp(x, 0, 319)));
    if (alignment != "vertical" && alignment != "both")
        put(*entry, "y", number(std::clamp(y, 0, 239)));
    return true;
}

bool LayoutDraft::set_text(const ItemSource &source, const std::string &text) {
    if (source.list != ItemList::texts)
        return false;
    auto entry = item(source);
    if (!entry)
        return false;
    JsonValue value;
    value.kind = JsonValue::Kind::string;
    value.scalar = safe_text(text);
    put(*entry, "text", std::move(value));
    return true;
}

bool LayoutDraft::set_image(const ItemSource &source, const std::string &filename) {
    if (source.list != ItemList::images || !valid_image(filename))
        return false;
    auto entry = item(source);
    if (!entry)
        return false;
    put(*entry, "image", string(image_file(filename)));
    return true;
}

bool LayoutDraft::remove(const ItemSource &source) {
    auto values = list(source);
    if (!values || source.index >= values->items.size())
        return false;
    values->items.erase(values->items.begin() + source.index);
    return true;
}

bool LayoutDraft::move(const ItemSource &source, size_t index) {
    auto values = list(source);
    if (!values || source.index >= values->items.size() || index >= values->items.size())
        return false;
    auto value = std::move(values->items[source.index]);
    values->items.erase(values->items.begin() + source.index);
    values->items.insert(values->items.begin() + index, std::move(value));
    return true;
}

std::optional<ItemSource> LayoutDraft::append(ItemList kind, const std::string &value) {
    if (value.empty() || (kind == ItemList::images && !valid_image(value)))
        return {};
    auto current = LayoutDocument::parse(serialize());
    auto entries = layout_items(current, kind);
    if (kind == ItemList::components &&
        std::any_of(entries.begin(), entries.end(),
                    [&](const auto &item) { return item.value == value; }))
        return {};
    const char *key = kind == ItemList::components ? "components"
                      : kind == ItemList::texts    ? "texts"
                                                   : "images";
    auto values = member(root_, key);
    if (!values) {
        JsonValue array;
        array.kind = JsonValue::Kind::array;
        put(root_, key, std::move(array));
        values = member(root_, key);
    }
    if (values->kind != JsonValue::Kind::array || values->items.size() >= 256)
        return {};
    JsonValue entry;
    entry.kind = JsonValue::Kind::object;
    std::string name = value;
    if (kind != ItemList::components) {
        std::string prefix = kind == ItemList::texts ? "text" : "image";
        size_t index = 1;
        do {
            name = prefix + std::to_string(index++);
        } while (std::any_of(entries.begin(), entries.end(),
                             [&](const auto &item) { return item.name == name; }));
    }
    put(entry, "name", string(name));
    if (kind == ItemList::texts)
        put(entry, "text", string(safe_text(value)));
    if (kind == ItemList::images)
        put(entry, "image", string(image_file(value)));
    put(entry, "x", number(0));
    put(entry, "y", number(0));
    values->items.push_back(std::move(entry));
    return ItemSource{kind, values->items.size() - 1, {}};
}
} // namespace companion::workshop::editor
