#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace companion::workshop::editor {

// Matches the source locator in the existing preview contract. Indices are
// valid only for the document revision that produced them.
enum class ItemList { components, texts, images };

struct ItemSource {
    ItemList list;
    std::size_t index;
    std::optional<std::size_t> container;
};

// Inputs for one editor session; platform UI objects do not belong here.
struct EditorContext {
    std::filesystem::path workspace;
    std::filesystem::path layout;
    std::string profile;
    std::string game_name;
};

using Revision = std::uint64_t;

} // namespace companion::workshop::editor
