#pragma once
#include <string>

namespace companion {
class LinuxSessionChannel {
  public:
    LinuxSessionChannel(int pid, int port, bool allow_host_loopback = false);
    bool alive() const;

  private:
    int pid_, port_;
    bool require_loopback_;
    std::string start_, network_;
};
} // namespace companion
