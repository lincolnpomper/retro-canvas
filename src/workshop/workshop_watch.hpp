#pragma once
#include <chrono>
#include <filesystem>
#include <map>
#include <vector>

namespace companion {
// A portable directory observer. Metadata only is sampled; decoding happens
// solely after changes, including files replaced by an editor's atomic save.
class WorkshopWatch {
  public:
    using Clock = std::chrono::steady_clock;

    struct Stamp {
        std::filesystem::file_time_type modified;
        uintmax_t bytes;

        bool operator==(const Stamp &b) const {
            return modified == b.modified && bytes == b.bytes;
        }
    };

    using Snapshot = std::map<std::filesystem::path, Stamp>;
    explicit WorkshopWatch(std::vector<std::filesystem::path> roots,
                           std::chrono::milliseconds interval = std::chrono::milliseconds(100),
                           std::chrono::milliseconds debounce = std::chrono::milliseconds(200));
    Snapshot snapshot() const;
    bool poll(Clock::time_point now = Clock::now());

  private:
    std::vector<std::filesystem::path> roots_;
    Snapshot previous_;
    std::chrono::milliseconds interval_, debounce_;
    Clock::time_point polled_, changed_;
    bool pending_ = false;
};
} // namespace companion
