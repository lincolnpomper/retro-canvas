#pragma once

#include "layout.hpp"

namespace cli {
companion::Json game_catalog(const std::filesystem::path &workspace,
                             const std::string &selected = {});
}
