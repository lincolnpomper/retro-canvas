#include "session_channel_linux.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <set>

namespace fs = std::filesystem;

namespace {
std::string process_start(int pid) {
    std::ifstream file("/proc/" + std::to_string(pid) + "/stat");
    std::string line;
    std::getline(file, line);
    const auto end = line.rfind(')');
    if (end == std::string::npos)
        return {};
    std::istringstream fields(line.substr(end + 2));
    std::string field;
    for (int n = 3; n <= 22; ++n) {
        if (!(fields >> field))
            return {};
        if (n == 3 && (field == "Z" || field == "X"))
            return {};
    }
    return field;
}

std::string link(const fs::path &path) {
    std::error_code error;
    auto target = fs::read_symlink(path, error);
    return error ? std::string{} : target.string();
}

bool socket_owned(int pid, int port, bool require_loopback, bool allow_wildcard) {
    const auto root = fs::path("/proc") / std::to_string(pid);
    std::set<std::string> owned;
    std::error_code error;
    fs::directory_iterator it(root / "fd", error), end;
    if (error)
        return false;
    for (; it != end; it.increment(error)) {
        if (error)
            return false;
        auto target = link(it->path());
        if (target.rfind("socket:[", 0) == 0 && target.back() == ']')
            owned.insert(target.substr(8, target.size() - 9));
    }
    bool found = false;
    for (const auto *name : {"udp", "udp6"}) {
        std::ifstream file(root / "net" / name);
        if (!file)
            return false;
        std::string line;
        std::getline(file, line);
        while (std::getline(file, line)) {
            std::istringstream fields(line);
            std::string slot, local, remote, state, tx, tr, retr, uid, timeout, inode;
            if (!(fields >> slot >> local >> remote >> state >> tx >> tr >> retr >> uid >>
                  timeout >> inode))
                return false;
            const auto colon = local.rfind(':');
            if (colon == std::string::npos)
                return false;
            unsigned value = 0;
            try {
                value = std::stoul(local.substr(colon + 1), nullptr, 16);
            } catch (...) {
                return false;
            }
            if (value == static_cast<unsigned>(port) && owned.count(inode)) {
                // The shared host network is safe only for IPv4 localhost.
                if (require_loopback || allow_wildcard) {
                    const auto address = local.substr(0, colon);
                    if (std::string(name) != "udp" ||
                        (address != "0100007F" && !(allow_wildcard && address == "00000000")))
                        return false;
                }
                found = true;
            }
        }
    }
    return found;
}
} // namespace

namespace companion {
LinuxSessionChannel::LinuxSessionChannel(int pid, int port, bool allow_host_loopback,
                                         bool allow_host_wildcard)
    : pid_(pid), port_(port), require_loopback_(false), allow_wildcard_(false) {
    if (pid <= 0 || port < 1 || port > 65535)
        throw std::invalid_argument("invalid session channel");
    start_ = process_start(pid);
    network_ = link(fs::path("/proc") / std::to_string(pid) / "ns/net");
    const auto system_network = link("/proc/1/ns/net");
    const bool host_network = network_ == system_network;
    require_loopback_ = host_network && !allow_host_wildcard;
    allow_wildcard_ = host_network && allow_host_wildcard;
    if (start_.empty() || network_.empty() || network_ != link("/proc/self/ns/net") ||
        system_network.empty() || (host_network && !allow_host_loopback) ||
        (allow_host_wildcard && !allow_host_loopback))
        throw std::runtime_error("cannot bind session process and network namespace");
}

bool LinuxSessionChannel::alive() const {
    return process_start(pid_) == start_ &&
           network_ == link(fs::path("/proc") / std::to_string(pid_) / "ns/net") &&
           socket_owned(pid_, port_, require_loopback_, allow_wildcard_);
}
} // namespace companion
