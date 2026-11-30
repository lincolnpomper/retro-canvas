#include <winsock2.h>
#include "companion.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
int main() {
    WSADATA data{}; if (WSAStartup(MAKEWORD(2,2), &data) != 0) return 1;
    SOCKET server = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); if (server == INVALID_SOCKET) return 1;
    sockaddr_in address{}; address.sin_family = AF_INET; address.sin_addr.s_addr = htonl(INADDR_LOOPBACK); address.sin_port = 0;
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) { closesocket(server); return 1; }
    int size = sizeof(address); if (getsockname(server, reinterpret_cast<sockaddr*>(&address), &size) != 0) { closesocket(server); return 1; }
    DWORD timeout = 3000; setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    std::thread responder([server] {
        for (int i=0; i<4; ++i) {
            sockaddr_in client{}; int size = sizeof(client); char bytes[512]{};
            int count = recvfrom(server, bytes, sizeof(bytes), 0, reinterpret_cast<sockaddr*>(&client), &size);
            if (count <= 0) return;
            const std::string command(bytes, static_cast<size_t>(count));
            std::string reply;
            if (command == "GET_STATUS") reply = "GET_STATUS PLAYING gba,game,crc32=a47246ae";
            else if (command == "READ_CORE_MEMORY 80000a0 4") reply = "READ_CORE_MEMORY 80000a0 01 02 03 04";
            else if (command == "READ_CORE_RAM 10 1") reply = "READ_CORE_RAM 10 7f";
            else if (command == "READ_CORE_MEMORY 8000010 1") reply = "READ_CORE_MEMORY 8000010 42";
            else return;
            sendto(server, reply.data(), static_cast<int>(reply.size()), 0, reinterpret_cast<sockaddr*>(&client), size);
        }
    });
    bool pass = false;
    try {
        companion::UdpReader reader(ntohs(address.sin_port)); auto first = reader.status(); auto start = std::chrono::steady_clock::now();
        auto memory = reader.read(0x080000a0, 4); auto elapsed = std::chrono::steady_clock::now() - start;
        companion::Json profile = {{"runtime", {{"memory", {{"command", "READ_CORE_RAM"}, {"address_base", 0x7e0000}, {"address_limit", 0x800000}}}, {"identity", {{"status_ids", {"core"}}}}}}};
        reader.configure(profile);
        const auto translated = reader.read(0x7e0010, 1);
        bool rejected = false;
        try { (void)reader.read(0x800000, 1); } catch (const std::invalid_argument &) { rejected = true; }
        profile["runtime"]["memory"] = {{"command", "READ_CORE_MEMORY"}, {"address_base", 0}, {"address_limit", uint64_t{1} << 32}};
        reader.configure(profile);
        const auto direct = reader.read(0x08000010, 1);
        pass = first.state == "PLAYING" && memory == companion::Bytes({1,2,3,4}) && elapsed >= std::chrono::milliseconds(90) &&
               translated == companion::Bytes({0x7f}) && rejected && direct == companion::Bytes({0x42});
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; }
    responder.join(); closesocket(server); WSACleanup();
    if (!pass) { std::cerr << "Windows UDP exchange or pacing failed\n"; return 1; }
    std::cout << "PASS: Windows UDP exchange and pacing\n"; return 0;
}
