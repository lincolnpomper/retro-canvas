#pragma once
#include "companion.hpp"
#include <filesystem>

namespace companion::preview {
// Resolves a layout with sample data into a render list that native Command Center
// previews draw without reimplementing layout rules. Empty sample selects the default.
Json build(const std::filesystem::path &workspace, const std::filesystem::path &layout,
           const std::filesystem::path &sample = {});
std::string component_label(const std::string &name, const std::string &description);
} // namespace companion::preview
