#pragma once
#include <string>

namespace companion {
class LinuxSessionChannel {
  public:
    LinuxSessionChannel(int pid, int port);
    bool alive() const;

  private:
    int pid_, port_;
    std::string start_, network_;
};
} // namespace companion
