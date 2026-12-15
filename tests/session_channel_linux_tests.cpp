#include "session_channel_linux.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <iostream>
#include <net/if.h>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc > 2 || (argc == 2 && std::string(argv[1]) != "--host-only"))
        return 1;
    // Some Linux hosts restrict access to PID 1's namespace to privileged users.
    // The channel must fail closed in that case; exercise it with privileges in CI.
    char namespace_link[128];
    if (readlink("/proc/1/ns/net", namespace_link, sizeof(namespace_link)) < 0 &&
        (errno == EACCES || errno == EPERM)) {
        try {
            companion::LinuxSessionChannel channel(getpid(), 55367, true);
            std::cerr << "channel accepted a session without namespace verification\n";
            return 1;
        } catch (const std::runtime_error &) {
        }
        std::cout << "PASS: inaccessible namespace is rejected; "
                     "SKIP: permission to inspect PID 1 network namespace is unavailable\n";
        return 77;
    }
    // Exercise host-network mode without requiring namespace privileges.
    int local = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in local_address{};
    local_address.sin_family = AF_INET;
    local_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (local < 0 ||
        bind(local, reinterpret_cast<sockaddr *>(&local_address), sizeof(local_address)) != 0)
        return 1;
    socklen_t address_size = sizeof(local_address);
    if (getsockname(local, reinterpret_cast<sockaddr *>(&local_address), &address_size) != 0)
        return 1;
    const int local_port = ntohs(local_address.sin_port);
    try {
        companion::LinuxSessionChannel channel(getpid(), local_port, true);
        if (!channel.alive())
            throw std::runtime_error("local UDP socket not detected");
        close(local);
        if (channel.alive())
            throw std::runtime_error("closed UDP socket still detected");
        int wildcard = socket(AF_INET, SOCK_DGRAM, 0);
        local_address.sin_addr.s_addr = htonl(INADDR_ANY);
        if (wildcard < 0 || bind(wildcard, reinterpret_cast<sockaddr *>(&local_address),
                                 sizeof(local_address)) != 0)
            return 1;
        if (channel.alive())
            throw std::runtime_error("wildcard UDP socket was accepted");
        companion::LinuxSessionChannel stock_channel(getpid(), local_port, true, true);
        if (!stock_channel.alive())
            throw std::runtime_error("stock host UDP socket was not detected");
        close(wildcard);
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    if (argc == 2) {
        std::cout << "PASS: host loopback, wildcard rejection and explicit stock policy\n";
        return 0;
    }
    if (unshare(CLONE_NEWNET) != 0) {
        std::cout << "PASS: host loopback; SKIP: network namespace unavailable\n";
        return 77;
    }
    int control = socket(AF_INET, SOCK_DGRAM, 0);
    if (control < 0)
        return 1;
    ifreq loop{};
    loop.ifr_name[0] = 'l';
    loop.ifr_name[1] = 'o';
    if (ioctl(control, SIOCGIFFLAGS, &loop) != 0)
        return 1;
    loop.ifr_flags |= IFF_UP;
    if (ioctl(control, SIOCSIFFLAGS, &loop) != 0)
        return 1;
    close(control);
    int ready[2];
    if (pipe(ready) != 0)
        return 1;
    const auto child = fork();
    if (child == 0) {
        close(ready[0]);
        int fd = socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(55367);
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0)
            _exit(2);
        const char value = 'x';
        if (write(ready[1], &value, 1) != 1)
            _exit(2);
        for (;;)
            pause();
    }
    close(ready[1]);
    char value = 0;
    bool passed = child > 0 && read(ready[0], &value, 1) == 1;
    if (passed) {
        try {
            companion::LinuxSessionChannel channel(child, 55367);
            companion::LinuxSessionChannel wrong(child, 55368);
            passed = channel.alive() && !wrong.alive();
            kill(child, SIGTERM);
            waitpid(child, nullptr, 0);
            passed = passed && !channel.alive();
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            passed = false;
        }
    }
    if (child > 0) {
        kill(child, SIGTERM);
        waitpid(child, nullptr, 0);
    }
    close(ready[0]);
    std::cout << (passed ? "PASS" : "FAIL") << ": isolated process and UDP socket identity\n";
    return passed ? 0 : 1;
}
