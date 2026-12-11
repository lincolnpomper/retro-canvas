#pragma once
#include <filesystem>
#include <functional>

namespace companion {
// A request is claimed before any work is done, so a failed capture is not retried.
void process_capture_request(const std::filesystem::path &directory,
                             const std::function<void()> &send);
// Validate the running session before sending a screenshot command.
void process_session_capture_request(const std::filesystem::path &directory,
                                     const std::function<void()> &verify,
                                     const std::function<void()> &send);
void render_capture_request(const std::filesystem::path &directory,
                            const std::function<void(const std::filesystem::path &)> &render);
} // namespace companion
