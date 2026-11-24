#pragma once
#include "companion.hpp"
#include <functional>

namespace companion {
struct WorkshopOptions {
    std::filesystem::path assets = "assets", layout, record, captures;
    std::filesystem::path sample_data = "workshop/sample-data", sample_file;
    std::string profile = "metroid-fusion", scenario = "normal";
    int scale = 1, seconds = 0, samples = 0;
    bool headless = false;
};

int run_workshop(const WorkshopOptions &, const std::function<bool()> &interrupted);
} // namespace companion
