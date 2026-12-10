#include "sha1.hpp"
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace cli {
namespace {
class SHA1 {
    std::array<uint32_t, 5> state{
        {0x67452301U, 0xefcdab89U, 0x98badcfeU, 0x10325476U, 0xc3d2e1f0U}};
    std::array<unsigned char, 64> buffer{};
    uint64_t total = 0;
    size_t used = 0;

    static uint32_t rotate(uint32_t n, unsigned bits) {
        return (n << bits) | (n >> (32 - bits));
    }

    void block(const unsigned char *data) {
        uint32_t words[80]{};
        for (int i = 0; i < 16; ++i)
            words[i] = (uint32_t(data[i * 4]) << 24) | (uint32_t(data[i * 4 + 1]) << 16) |
                       (uint32_t(data[i * 4 + 2]) << 8) | data[i * 4 + 3];
        for (int i = 16; i < 80; ++i)
            words[i] = rotate(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^ words[i - 16], 1);
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20) {
                f = (b & c) | (~b & d);
                k = 0x5a827999U;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ed9eba1U;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8f1bbcdcU;
            } else {
                f = b ^ c ^ d;
                k = 0xca62c1d6U;
            }
            auto temp = rotate(a, 5) + f + e + k + words[i];
            e = d;
            d = c;
            c = rotate(b, 30);
            b = a;
            a = temp;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
    }

  public:
    void update(const unsigned char *data, size_t length) {
        total += length;
        while (length) {
            size_t take = std::min(length, buffer.size() - used);
            std::memcpy(buffer.data() + used, data, take);
            used += take;
            data += take;
            length -= take;
            if (used == buffer.size()) {
                block(buffer.data());
                used = 0;
            }
        }
    }

    std::string finish() {
        const uint64_t bits = total * 8;
        unsigned char padding[64] = {0x80};
        auto padding_size = used < 56 ? 56 - used : 120 - used;
        update(padding, padding_size);
        unsigned char length[8];
        for (int i = 0; i < 8; ++i)
            length[i] = static_cast<unsigned char>(bits >> (56 - i * 8));
        update(length, 8);
        std::ostringstream out;
        out << std::hex << std::setfill('0');
        for (auto word : state)
            out << std::setw(8) << word;
        return out.str();
    }
};
} // namespace

std::string sha1_bytes(const unsigned char *data, size_t size) {
    SHA1 digest;
    digest.update(data, size);
    return digest.finish();
}

std::string sha1_file(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Cannot read ROM: " + path.string());
    SHA1 digest;
    std::array<unsigned char, 64 * 1024> block{};
    while (file) {
        file.read(reinterpret_cast<char *>(block.data()), block.size());
        auto count = file.gcount();
        if (count > 0)
            digest.update(block.data(), static_cast<size_t>(count));
    }
    if (!file.eof())
        throw std::runtime_error("Error reading ROM: " + path.string());
    return digest.finish();
}
} // namespace cli
