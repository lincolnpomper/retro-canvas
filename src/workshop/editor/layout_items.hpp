#pragma once
#include "editor_types.hpp"
#include "layout_document.hpp"
#include <vector>

namespace companion::workshop::editor {
struct LayoutItem {
    ItemSource source;
    std::string name;
    std::string value;
    int x = 0, y = 0;
    bool edits_x = true, edits_y = true;
};

// Root items precede grouped items, preserving the document order and indices.
std::vector<LayoutItem> layout_items(const LayoutDocument &document, ItemList list);
std::string compact_component_name(const std::string &name);
} // namespace companion::workshop::editor
