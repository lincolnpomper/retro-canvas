#pragma once
#include "companion.hpp"
#include <chrono>
#include <optional>

namespace companion {
// Record changed snapshots at most once per interval; repeated samples stay quiet.
class SessionEvents {
  public:
    std::optional<Json> update(const Sample &sample, std::chrono::steady_clock::time_point now) {
        Json event{{"state", sample.state},
                   {"profile", sample.profile},
                   {"values", sample.values},
                   {"text_values", sample.text_values},
                   {"error", sample.error}};
        if (last_ && *last_ == event)
            return std::nullopt;
        if (last_time_ && now - *last_time_ < std::chrono::seconds(5))
            return std::nullopt;
        last_ = event;
        last_time_ = now;
        return event;
    }

  private:
    std::optional<Json> last_;
    std::optional<std::chrono::steady_clock::time_point> last_time_;
};
} // namespace companion
