#pragma once
#include "companion.hpp"
#include <filesystem>

namespace cli {
companion::Json validate_layout(const std::filesystem::path &workspace,
                                const std::filesystem::path &layout);
}
