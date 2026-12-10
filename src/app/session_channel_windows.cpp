#include "session_channel_windows.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <vector>
#include <stdexcept>

namespace companion {
struct WindowsSessionChannel::Impl {
    HANDLE process;
    DWORD pid;
    int port;
};

WindowsSessionChannel::WindowsSessionChannel(unsigned long pid, int port)
    : impl_(std::make_unique<Impl>()) {
    if (!pid || port < 1 || port > 65535)
        throw std::invalid_argument("invalid session channel");
    impl_->pid = pid;
    impl_->port = port;
    impl_->process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!impl_->process)
        throw std::runtime_error("cannot open session process");
}

WindowsSessionChannel::~WindowsSessionChannel() {
    if (impl_->process)
        CloseHandle(impl_->process);
}

bool WindowsSessionChannel::alive() const {
    if (WaitForSingleObject(impl_->process, 0) != WAIT_TIMEOUT)
        return false;
    ULONG size = 0;
    if (GetExtendedUdpTable(nullptr, &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0) !=
        ERROR_INSUFFICIENT_BUFFER)
        return false;
    std::vector<unsigned char> bytes(size);
    if (GetExtendedUdpTable(bytes.data(), &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0) !=
        NO_ERROR)
        return false;
    auto table = reinterpret_cast<const MIB_UDPTABLE_OWNER_PID *>(bytes.data());
    bool loopback = false;
    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const auto &entry = table->table[i];
        if (entry.dwOwningPid == impl_->pid &&
            ntohs(static_cast<u_short>(entry.dwLocalPort)) == impl_->port) {
            if (entry.dwLocalAddr != htonl(INADDR_LOOPBACK))
                return false;
            loopback = true;
        }
    }
    if (!loopback)
        return false;
    size = 0;
    const auto status =
        GetExtendedUdpTable(nullptr, &size, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0);
    if (status == NO_ERROR && size == 0)
        return true;
    if (status != ERROR_INSUFFICIENT_BUFFER || !size)
        return false;
    std::vector<unsigned char> ipv6(size);
    if (GetExtendedUdpTable(ipv6.data(), &size, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0) !=
        NO_ERROR)
        return false;
    auto table6 = reinterpret_cast<const MIB_UDP6TABLE_OWNER_PID *>(ipv6.data());
    for (DWORD i = 0; i < table6->dwNumEntries; ++i) {
        const auto &entry = table6->table[i];
        if (entry.dwOwningPid == impl_->pid &&
            ntohs(static_cast<u_short>(entry.dwLocalPort)) == impl_->port)
            return false;
    }
    return true;
}
} // namespace companion
