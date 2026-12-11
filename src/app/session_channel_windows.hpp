#pragma once
#include <memory>

namespace companion {
// Owns a process handle and validates the command endpoint before use.
class WindowsSessionChannel {
  public:
    WindowsSessionChannel(unsigned long pid, int port);
    ~WindowsSessionChannel();
    WindowsSessionChannel(const WindowsSessionChannel &) = delete;
    WindowsSessionChannel &operator=(const WindowsSessionChannel &) = delete;
    bool alive() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace companion
