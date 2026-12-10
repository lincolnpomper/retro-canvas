#pragma once
#include <filesystem>
#include <string>

namespace cli {
std::string sha256_file(const std::filesystem::path &file);
}
