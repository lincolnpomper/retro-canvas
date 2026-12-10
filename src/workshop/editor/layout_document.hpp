#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace companion::workshop::editor {

// Numbers retain their source spelling (including exponent and sign). Objects
// retain insertion order. Mutation and serialization are deliberately absent.
struct JsonValue {
    enum class Kind { null, boolean, number, string, array, object };
    Kind kind = Kind::null;
    bool boolean = false;
    std::string scalar;
    std::vector<JsonValue> items;
    std::vector<std::pair<std::string, JsonValue>> members;

    const JsonValue *find(const std::string &key) const;
};

class LayoutDocument {
  public:
    static LayoutDocument parse(std::string bytes);
    static LayoutDocument open(const std::filesystem::path &path);

    const JsonValue &root() const {
        return root_;
    }

    const std::string &original_bytes() const {
        return bytes_;
    }

  private:
    LayoutDocument(std::string bytes, JsonValue root);
    std::string bytes_;
    JsonValue root_;
};

} // namespace companion::workshop::editor
