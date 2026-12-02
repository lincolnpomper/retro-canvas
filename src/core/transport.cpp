#include "companion.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <limits>
#include <sstream>
#include <thread>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace companion {
namespace {
uint32_t hex(const std::string &text) {
    uint32_t value = 0;
    auto result = std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (text.empty() || result.ec != std::errc{} || result.ptr != text.data() + text.size())
        throw ProtocolError("invalid hexadecimal number");
    return value;
}

std::string crc_string(uint32_t value) {
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(8) << value;
    return out.str();
}

struct Socket {
#ifdef _WIN32
    SOCKET fd = INVALID_SOCKET;

    Socket() {
        static const bool initialized = [] {
            WSADATA data{};
            return WSAStartup(MAKEWORD(2, 2), &data) == 0;
        }();
        if (!initialized)
            throw ProtocolError("WSAStartup failed");
        fd = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd == INVALID_SOCKET)
            throw ProtocolError("socket failed");
    }

    ~Socket() {
        closesocket(fd);
    }
#else
    int fd = socket(AF_INET, SOCK_DGRAM, 0);

    Socket() {
        if (fd < 0 || fd >= FD_SETSIZE) {
            if (fd >= 0)
                close(fd);
            throw ProtocolError("socket failed");
        }
    }

    ~Socket() {
        close(fd);
    }
#endif
    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;
};
} // namespace

UdpReader::UdpReader(int port, bool fast_verified_session) : port_(port) {
    if (port < 1 || port > 65535)
        throw std::invalid_argument("invalid UDP port");
#ifdef _WIN32
    if (fast_verified_session) {
        exchange_interval_ = std::chrono::milliseconds(20);
        allow_missing_crc_ = true;
    }
#else
    (void)fast_verified_session;
#endif
}

std::vector<std::string> UdpReader::exchange(const std::vector<std::string> &commands, bool verification) {
#ifdef _WIN32
    // The Windows RetroArch build may drop immediately successive requests from
    // different ephemeral sockets. Leave one short interval after each reply.
    if (!verification && last_exchange_ != std::chrono::steady_clock::time_point{})
        std::this_thread::sleep_until(last_exchange_ + exchange_interval_);
#else
    (void)verification;
#endif
    Socket sock;
    int receive_buffer = 1024 * 1024;
    setsockopt(sock.fd, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char *>(&receive_buffer), sizeof(receive_buffer));
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(static_cast<uint16_t>(port_));
    endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(sock.fd, reinterpret_cast<sockaddr *>(&endpoint), sizeof(endpoint)) != 0)
        throw ProtocolError("UDP connect failed");
    for (const auto &cmd : commands)
        if (send(sock.fd, cmd.data(), static_cast<int>(cmd.size()), 0) !=
            static_cast<int>(cmd.size()))
            throw ProtocolError("UDP send failed");
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
    std::vector<std::string> replies;
    // A new socket per exchange prevents late replies from previous samples.
    // Bound both elapsed time and packet count; malformed/duplicate batches fail closed.
    while (replies.size() < commands.size()) {
        auto left = std::chrono::duration_cast<std::chrono::microseconds>(
                        deadline - std::chrono::steady_clock::now())
                        .count();
        if (left <= 0)
            throw ProtocolError("RetroArch timeout");
        timeval timeout{};
        timeout.tv_sec = static_cast<decltype(timeout.tv_sec)>(left / 1000000);
        timeout.tv_usec = static_cast<decltype(timeout.tv_usec)>(left % 1000000);
        fd_set set;
        FD_ZERO(&set);
        FD_SET(sock.fd, &set);
#ifdef _WIN32
        int ready = select(0, &set, nullptr, nullptr, &timeout);
#else
        int ready = select(sock.fd + 1, &set, nullptr, nullptr, &timeout);
#endif
        if (ready <= 0) {
#ifdef _WIN32
            const auto detail = ready == 0 ? std::string("timeout") : "socket error " + std::to_string(WSAGetLastError());
#else
            const auto detail = ready == 0 ? std::string("timeout") : std::string("socket error");
#endif
            throw ProtocolError("RetroArch " + detail + " during " + (commands.empty() ? std::string("request") : commands.front()));
        }
        char buffer[8192];
        int n = static_cast<int>(recv(sock.fd, buffer, sizeof(buffer), 0));
        if (n < 0)
            throw ProtocolError("RetroArch unavailable");
        if (n <= 0 || n >= static_cast<int>(sizeof(buffer)))
            throw ProtocolError("invalid UDP packet size");
        std::string text(buffer, static_cast<size_t>(n));
        while (!text.empty() && (text.back() == '\0' || text.back() == '\r' ||
                                 text.back() == '\n' || text.back() == ' '))
            text.pop_back();
        for (unsigned char ch : text)
            if (ch < 32 || ch > 126)
                throw ProtocolError("non-ASCII UDP reply");
        replies.push_back(std::move(text));
    }
#ifdef _WIN32
    last_exchange_ = std::chrono::steady_clock::now();
#endif
    return replies;
}

Status UdpReader::parse_status(const std::string &text, bool allow_missing_crc) {
    if (text == "GET_STATUS CONTENTLESS")
        return {"CONTENTLESS", "", ""};
    const std::string prefix = "GET_STATUS ";
    if (text.compare(0, prefix.size(), prefix) != 0)
        throw ProtocolError("invalid status prefix");
    auto split = text.find(' ', prefix.size()), crc = text.rfind(",crc32=");
    if (split == std::string::npos || (!allow_missing_crc && crc == std::string::npos) ||
        (crc != std::string::npos && crc <= split))
        throw ProtocolError("missing content identity");
    auto state = text.substr(prefix.size(), split - prefix.size());
    auto identity = text.substr(split + 1, crc == std::string::npos ? crc : crc - split - 1);
    auto checksum = crc == std::string::npos ? std::string() : text.substr(crc + 7);
    if ((state != "PLAYING" && state != "PAUSED") || identity.find(',') == std::string::npos ||
        identity.back() == ',' || (crc != std::string::npos && (checksum.empty() || checksum.size() > 8)))
        throw ProtocolError("invalid content identity");
    return {state, identity, checksum.empty() ? std::string() : crc_string(hex(checksum))};
}

Bytes UdpReader::parse_memory(const std::string &text, uint32_t address, size_t size,
                              const std::string &expected_command) {
    std::istringstream in(text);
    std::string command, addr, byte;
    if (!(in >> command >> addr) || command != expected_command || hex(addr) != address)
        throw ProtocolError("wrong memory reply address or prefix");
    Bytes result;
    while (in >> byte) {
        if (byte == "-1")
            throw ProtocolError("core memory unavailable");
        if (byte.size() != 2 || result.size() >= size)
            throw ProtocolError("oversized or invalid memory reply");
        auto value = hex(byte);
        if (value > 255)
            throw ProtocolError("invalid byte");
        result.push_back(static_cast<uint8_t>(value));
    }
    if (result.size() != size)
        throw ProtocolError("truncated memory reply");
    return result;
}

Status UdpReader::status() {
    return parse_status(exchange({"GET_STATUS"}).front(), allow_missing_crc_);
}

void UdpReader::configure(const Json &profile) {
    const bool snes = profile.value("system", "") == "snes";
    memory_command_ = snes ? "READ_CORE_RAM" : "READ_CORE_MEMORY";
    bus_base_ = snes ? 0x7e0000 : 0;
}

Blocks UdpReader::regions(const Regions &regions) {
    return read_regions(regions, false);
}

Blocks UdpReader::verification_regions(const Regions &regions) {
    return read_regions(regions, true);
}

Blocks UdpReader::read_regions(const Regions &regions, bool verification) {
    if (regions.empty() || regions.size() > 32)
        throw std::invalid_argument("invalid region count");
    std::map<uint32_t, size_t> pending;
    std::vector<std::string> commands;
    for (auto [address, size] : regions) {
        if (address < bus_base_ ||
            (bus_base_ && uint64_t(address) + size > uint64_t(bus_base_) + 0x20000))
            throw std::invalid_argument("SNES read outside WRAM");
        address -= bus_base_;
        if (!size || size > 512 || uint64_t(address) + size > (uint64_t{1} << 32) ||
            !pending.emplace(address, size).second)
            throw std::invalid_argument("invalid memory range");
        std::ostringstream out;
        out << memory_command_ << ' ' << std::hex << address << ' ' << std::dec << size;
        commands.push_back(out.str());
    }
    Blocks blocks;
    for (const auto &reply : exchange(commands, verification)) {
        std::istringstream in(reply);
        std::string cmd, token;
        if (!(in >> cmd >> token))
            throw ProtocolError("malformed memory batch");
        auto address = hex(token);
        auto it = pending.find(address);
        if (it == pending.end())
            throw ProtocolError("unexpected or duplicate memory reply");
        blocks[address + bus_base_] = parse_memory(reply, address, it->second, memory_command_);
        pending.erase(it);
    }
    return blocks;
}
} // namespace companion
