#pragma once
#include "companion.hpp"
#include <functional>

namespace companion {
struct WorkshopOptions {
    std::filesystem::path assets = "profile", layout, record, captures;
    std::filesystem::path sample_data = "sample-data", sample_file;
    std::string profile;
    int scale = 1, seconds = 0, samples = 0, fullscreen_display = -1;
    bool headless = false;
};

int run_workshop(const WorkshopOptions &, const std::function<bool()> &interrupted);
} // namespace companion
