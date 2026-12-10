#pragma once

#include "../../../../src/workshop/editor/editor_types.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <optional>
#include <nlohmann/json.hpp>

namespace retro_canvas::windows::workshop {

// Preview results will carry the revision they represent so stale work cannot
// replace a newer edit or enable saving the wrong draft.
struct PreviewRevision {
    companion::workshop::editor::Revision requested = 0;
    companion::workshop::editor::Revision accepted = 0;
};

// The rasterizer consumes the same resolved render list as the Mac editor;
// it is independent of SDL and does not alter the production Canvas.
std::vector<uint8_t> renderPreviewBitmap(const nlohmann::json &document);

struct PreviewRect {
    int x, y, width, height;
};

std::optional<PreviewRect> selectionFrame(const nlohmann::json &document,
                                          const companion::workshop::editor::ItemSource &source);

struct PreviewResult {
    std::vector<uint8_t> bitmap;
    std::string error;
    nlohmann::json document;
};

PreviewResult loadWorkshopPreview(const std::filesystem::path &cli,
                                  const std::filesystem::path &workspace,
                                  const std::filesystem::path &layout, const std::wstring &game,
                                  const std::string &draft = {});

} // namespace retro_canvas::windows::workshop
