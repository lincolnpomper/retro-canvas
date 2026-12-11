#include "session_channel_windows.hpp"
#include <winsock2.h>
#include <windows.h>
#include <iostream>
#include <stdexcept>

namespace {
SOCKET bind_socket(unsigned long address, unsigned short &port) {
    auto socket_handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_handle == INVALID_SOCKET)
        throw std::runtime_error("socket failed");
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_addr.s_addr = htonl(address);
    endpoint.sin_port = 0;
    if (bind(socket_handle, reinterpret_cast<sockaddr *>(&endpoint), sizeof(endpoint)) != 0)
        throw std::runtime_error("bind failed");
    int length = sizeof(endpoint);
    if (getsockname(socket_handle, reinterpret_cast<sockaddr *>(&endpoint), &length) != 0)
        throw std::runtime_error("getsockname failed");
    port = ntohs(endpoint.sin_port);
    return socket_handle;
}
} // namespace

int main() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        return 1;
    try {
        unsigned short port = 0;
        auto local = bind_socket(INADDR_LOOPBACK, port);
        companion::WindowsSessionChannel valid(GetCurrentProcessId(), port);
        if (!valid.alive())
            throw std::runtime_error("owned loopback endpoint rejected");
        closesocket(local);
        if (valid.alive())
            throw std::runtime_error("closed endpoint accepted");
        auto wildcard = bind_socket(INADDR_ANY, port);
        companion::WindowsSessionChannel unsafe(GetCurrentProcessId(), port);
        if (unsafe.alive())
            throw std::runtime_error("wildcard endpoint accepted");
        closesocket(wildcard);
        WSACleanup();
        std::cout << "PASS: endpoint process, loopback and closure checks\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        WSACleanup();
        return 1;
    }
}
