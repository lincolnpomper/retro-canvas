#include "sha256.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace cli {
namespace {
class SHA256 {
    std::array<uint32_t, 8> state{{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU, 0x510e527fU,
                                   0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U}};
    std::array<unsigned char, 64> buffer{};
    uint64_t total = 0;
    size_t used = 0;

    static uint32_t rotate(uint32_t v, unsigned n) {
        return (v >> n) | (v << (32 - n));
    }

    void block(const unsigned char *p) {
        static constexpr uint32_t k[64] = {
            0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U,
            0x923f82a4U, 0xab1c5ed5U, 0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
            0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U, 0xe49b69c1U, 0xefbe4786U,
            0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
            0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U,
            0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
            0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U, 0xa2bfe8a1U, 0xa81a664bU,
            0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
            0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU,
            0x5b9cca4fU, 0x682e6ff3U, 0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
            0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};
        uint32_t w[64]{};
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) |
                   (uint32_t(p[i * 4 + 2]) << 8) | p[i * 4 + 3];
        for (int i = 16; i < 64; ++i) {
            auto a = rotate(w[i - 15], 7) ^ rotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
            auto b = rotate(w[i - 2], 17) ^ rotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + a + w[i - 7] + b;
        }
        auto a = state[0], b = state[1], c = state[2], d = state[3], e = state[4], f = state[5],
             g = state[6], h = state[7];
        for (int i = 0; i < 64; ++i) {
            auto s1 = rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25), choose = (e & f) ^ ((~e) & g);
            auto t1 = h + s1 + choose + k[i] + w[i];
            auto s0 = rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22);
            auto majority = (a & b) ^ (a & c) ^ (b & c);
            auto t2 = s0 + majority;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

  public:
    void update(const unsigned char *p, size_t n) {
        total += n;
        while (n) {
            auto take = std::min(n, buffer.size() - used);
            std::memcpy(buffer.data() + used, p, take);
            used += take;
            p += take;
            n -= take;
            if (used == buffer.size()) {
                block(buffer.data());
                used = 0;
            }
        }
    }

    std::string finish() {
        auto bits = total * 8;
        unsigned char padding[64] = {0x80};
        update(padding, used < 56 ? 56 - used : 120 - used);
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

std::string sha256_file(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Cannot read file: " + path.string());
    SHA256 digest;
    std::array<unsigned char, 64 * 1024> block{};
    while (file) {
        file.read(reinterpret_cast<char *>(block.data()), block.size());
        auto n = file.gcount();
        if (n > 0)
            digest.update(block.data(), static_cast<size_t>(n));
    }
    if (!file.eof())
        throw std::runtime_error("Error reading file: " + path.string());
    return digest.finish();
}
} // namespace cli
