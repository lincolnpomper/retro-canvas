#pragma once
#include <filesystem>
#include <string>

namespace cli {
size_t format_cpp(const std::filesystem::path &root, bool check,
                  const std::filesystem::path &formatter = "clang-format");
}
