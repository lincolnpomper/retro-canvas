#pragma once
#include <filesystem>
#include <string>

namespace retro_canvas::windows::workshop {
enum class SaveStatus { saved, changed, failed };

struct SaveResult {
    SaveStatus status;
    std::string error;
};

// Writes a same-directory temporary file and replaces the original only if its
// contents still match the bytes that were opened or most recently saved.
SaveResult saveLayout(const std::filesystem::path &file, const std::string &expected,
                      const std::string &replacement);
} // namespace retro_canvas::windows::workshop
