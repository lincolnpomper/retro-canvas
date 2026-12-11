#pragma once
#include <filesystem>
#include <cstddef>
#include <string>

namespace cli {
// ROM identity compatibility only; SHA-1 is not suitable for new security protocols.
std::string sha1_bytes(const unsigned char *data, size_t size);
std::string sha1_file(const std::filesystem::path &file);
} // namespace cli
