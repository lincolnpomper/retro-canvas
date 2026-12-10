#pragma once
#include <filesystem>
#include <string>

namespace cli {
struct ReferenceResult {
    size_t files = 0, repositories = 0;
    uintmax_t bytes = 0;
};

ReferenceResult memory_references(const std::filesystem::path &root, bool verify,
                                  const std::filesystem::path &curl = "curl");
} // namespace cli
