#pragma once

#include "workshop_editor_model.hpp"
#include <optional>

namespace retro_canvas::windows::workshop {

// Owns the current inline editor session. No session means the existing
// Workshop card remains visible.
struct EditorHost {
    std::optional<EditorState> editor;
};

} // namespace retro_canvas::windows::workshop
