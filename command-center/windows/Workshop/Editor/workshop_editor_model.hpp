#pragma once

#include "../../../../src/workshop/editor/editor_types.hpp"
#include "../../../../src/workshop/editor/layout_document.hpp"
#include "../../../../src/workshop/editor/layout_draft.hpp"
#include <array>
#include <optional>
#include <vector>
#include <memory>

namespace retro_canvas::windows::workshop {

// Native session state only. Document rules and mutations live in the shared
// editor core; the host owns preview validation and file persistence.
struct EditorState {
    companion::workshop::editor::EditorContext context;
    std::optional<companion::workshop::editor::LayoutDocument> document;
    std::optional<companion::workshop::editor::LayoutDraft> draft;
    bool dirty = false;
    std::string saved_bytes, saved_draft;
    std::optional<companion::workshop::editor::Revision> previewed_revision;
    companion::workshop::editor::ItemList tab = companion::workshop::editor::ItemList::components;
    std::array<std::optional<companion::workshop::editor::ItemSource>, 3> selections{};
    std::vector<std::string> component_catalog;
    std::vector<std::string> image_catalog;
    std::wstring image_catalog_error;
    std::shared_ptr<std::string> new_text = std::make_shared<std::string>();
    companion::workshop::editor::Revision revision = 0;
};

} // namespace retro_canvas::windows::workshop
