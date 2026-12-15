#pragma once
#include <string>

namespace companion {
class LinuxSessionChannel {
  public:
    LinuxSessionChannel(int pid, int port, bool allow_host_loopback = false,
                        bool allow_host_wildcard = false);
    bool alive() const;

  private:
    int pid_, port_;
    bool require_loopback_, allow_wildcard_;
    std::string start_, network_;
};
} // namespace companion
