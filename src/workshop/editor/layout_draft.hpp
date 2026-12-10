#pragma once
#include "layout_document.hpp"
#include "editor_types.hpp"
#include <string>

namespace companion::workshop::editor {
// Editable in-memory draft. Disk I/O and preview-before-save are managed by the host.
class LayoutDraft {
  public:
    explicit LayoutDraft(const LayoutDocument &document) : root_(document.root()) {}

    std::string serialize() const;
    bool set_position(const ItemSource &source, int x, int y);
    bool set_text(const ItemSource &source, const std::string &text);
    bool set_image(const ItemSource &source, const std::string &filename);
    bool remove(const ItemSource &source);
    bool move(const ItemSource &source, std::size_t index);
    // Return no value if full, invalid, or (for components) already present.
    std::optional<ItemSource> append(ItemList list, const std::string &value);

  private:
    JsonValue root_;
    JsonValue *item(const ItemSource &source);
    JsonValue *list(const ItemSource &source);
};
} // namespace companion::workshop::editor
