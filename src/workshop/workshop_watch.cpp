#include "workshop_watch.hpp"
#include <algorithm>
#include <cctype>

namespace companion {
WorkshopWatch::WorkshopWatch(std::vector<std::filesystem::path> roots,
                             std::chrono::milliseconds interval, std::chrono::milliseconds debounce)
    : roots_(std::move(roots)), interval_(interval), debounce_(debounce),
      polled_(Clock::now() - interval), changed_(polled_) {
    previous_ = snapshot();
}

WorkshopWatch::Snapshot WorkshopWatch::snapshot() const {
    Snapshot result;
    auto add = [&](const std::filesystem::path &path) {
        auto ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        if (ext != ".json" && ext != ".png")
            return;
        std::error_code ec;
        auto time = std::filesystem::last_write_time(path, ec);
        if (ec)
            return;
        auto size = std::filesystem::file_size(path, ec);
        if (ec)
            return;
        result[std::filesystem::absolute(path).lexically_normal()] = {time, size};
    };
    for (const auto &root : roots_) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(root, ec)) {
            add(root);
            continue;
        }
        std::filesystem::recursive_directory_iterator it(
            root, std::filesystem::directory_options::skip_permission_denied, ec),
            end;
        while (!ec && it != end) {
            if (it->is_regular_file(ec))
                add(it->path());
            it.increment(ec);
        }
    }
    return result;
}

bool WorkshopWatch::poll(Clock::time_point now) {
    if (now - polled_ < interval_)
        return false;
    polled_ = now;
    auto current = snapshot();
    if (current != previous_) {
        previous_ = std::move(current);
        changed_ = now;
        pending_ = true;
    }
    if (pending_ && now - changed_ >= debounce_) {
        pending_ = false;
        return true;
    }
    return false;
}
} // namespace companion
