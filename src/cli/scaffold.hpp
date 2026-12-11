#pragma once
#include <filesystem>
#include <string>

namespace cli {
void scaffold(const std::filesystem::path &workspace, const std::string &game,
              const std::string &system, const std::string &title, std::string initials);
}
