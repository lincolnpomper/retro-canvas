#pragma once
#include <filesystem>
#include <string>

namespace cli {
// Returns the matching ZIP member, or an empty string for an extracted ROM.
std::string verify_console_rom(const std::filesystem::path &path, const std::string &expected_sha1);
// Writes a verified copy into a new session file; never overwrites a destination.
void copy_console_rom(const std::filesystem::path &path, const std::string &expected_sha1,
                      const std::filesystem::path &destination);
} // namespace cli
