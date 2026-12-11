#include "companion.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

int main() {
    const int server = socket(AF_INET, SOCK_DGRAM, 0);
    if (server < 0)
        return 1;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(server, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0)
        return 1;
    socklen_t size = sizeof(address);
    if (getsockname(server, reinterpret_cast<sockaddr *>(&address), &size) != 0)
        return 1;
    timeval timeout{3, 0};
    setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    std::vector<std::string> commands;
    std::thread responder([&] {
        for (int i = 0; i < 3; ++i) {
            char buffer[256];
            sockaddr_in client{};
            socklen_t client_size = sizeof(client);
            const auto count = recvfrom(server, buffer, sizeof(buffer), 0,
                                        reinterpret_cast<sockaddr *>(&client), &client_size);
            if (count <= 0)
                return;
            commands.emplace_back(buffer, static_cast<size_t>(count));
            if (commands.back() == "GET_STATUS") {
                const std::string reply = "GET_STATUS PLAYING gba,game,crc32=12345678";
                sendto(server, reply.data(), reply.size(), 0, reinterpret_cast<sockaddr *>(&client),
                       client_size);
            }
        }
    });
    bool ok = false;
    try {
        companion::UdpReader reader(ntohs(address.sin_port), true);
        const auto before = reader.status();
        reader.request_screenshot();
        const auto after = reader.status();
        ok = before.state == "PLAYING" && after.state == "PLAYING";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
    }
    responder.join();
    close(server);
    ok = ok && commands == std::vector<std::string>{"GET_STATUS", "SCREENSHOT", "GET_STATUS"};
    if (!ok) {
        std::cerr << "Screenshot interrupted the UDP exchange.\n";
        return 1;
    }
    std::cout << "PASS: screenshot is serialized between UDP exchanges\n";
    return 0;
}
