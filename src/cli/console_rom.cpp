#include "console_rom.hpp"
#include "sha1.hpp"
#include <stb/stb_image.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <regex>
#include <stdexcept>
#include <vector>
namespace fs = std::filesystem;

namespace cli {
namespace {
uint16_t u16(const std::vector<unsigned char> &v, size_t p) {
    if (p > v.size() || v.size() - p < 2)
        throw std::runtime_error("Truncated ZIP.");
    return uint16_t(v[p]) | (uint16_t(v[p + 1]) << 8);
}

uint32_t u32(const std::vector<unsigned char> &v, size_t p) {
    if (p > v.size() || v.size() - p < 4)
        throw std::runtime_error("Truncated ZIP.");
    return uint32_t(v[p]) | (uint32_t(v[p + 1]) << 8) | (uint32_t(v[p + 2]) << 16) |
           (uint32_t(v[p + 3]) << 24);
}

uint32_t crc32(const unsigned char *data, size_t size) {
    uint32_t crc = 0xffffffffU;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
    }
    return crc ^ 0xffffffffU;
}

bool rom_name(const std::string &name) {
    auto dot = name.find_last_of('.');
    if (dot == std::string::npos)
        return false;
    auto ext = name.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".gba" || ext == ".sfc" || ext == ".smc";
}
} // namespace

static std::string inspect_rom(const fs::path &path, const std::string &expected_sha1,
                               std::vector<unsigned char> *contents, bool single_rom = false) {
    if (!std::regex_match(expected_sha1, std::regex("[a-fA-F0-9]{40}")))
        throw std::runtime_error("Invalid expected ROM SHA-1.");
    std::string expected = expected_sha1;
    std::transform(expected.begin(), expected.end(), expected.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (!fs::is_regular_file(path))
        throw std::runtime_error("ROM file not found: " + path.string());
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension != ".zip") {
        if (sha1_file(path) != expected)
            throw std::runtime_error("ROM SHA-1 does not match this profile.");
        if (contents) {
            auto size = fs::file_size(path);
            if (size > 16U * 1024 * 1024)
                throw std::runtime_error("ROM exceeds 16 MiB.");
            std::ifstream in(path, std::ios::binary);
            contents->resize(static_cast<size_t>(size));
            if (!in.read(reinterpret_cast<char *>(contents->data()),
                         static_cast<std::streamsize>(size)))
                throw std::runtime_error("Cannot read ROM.");
            if (sha1_bytes(contents->data(), contents->size()) != expected)
                throw std::runtime_error("ROM changed while being copied.");
        }
        return {};
    }
    auto size = fs::file_size(path);
    if (size < 22 || size > 256U * 1024 * 1024)
        throw std::runtime_error("ZIP size is invalid or exceeds 256 MiB.");
    std::ifstream in(path, std::ios::binary);
    std::vector<unsigned char> data(static_cast<size_t>(size));
    if (!in.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(data.size())))
        throw std::runtime_error("Cannot read ROM ZIP.");
    size_t eocd = std::string::npos, earliest = data.size() > 65557 ? data.size() - 65557 : 0;
    for (size_t p = data.size() - 22;; --p) {
        if (u32(data, p) == 0x06054b50U && p + 22 + u16(data, p + 20) == data.size()) {
            eocd = p;
            break;
        }
        if (p == earliest)
            break;
    }
    if (eocd == std::string::npos || u16(data, eocd + 4) != 0 || u16(data, eocd + 6) != 0 ||
        u16(data, eocd + 8) != u16(data, eocd + 10))
        throw std::runtime_error("Invalid or multi-disk ZIP.");
    auto count = u16(data, eocd + 10);
    size_t central = u32(data, eocd + 16), central_size = u32(data, eocd + 12);
    if (central > eocd || central_size > eocd - central)
        throw std::runtime_error("Invalid ZIP central directory.");
    const auto central_end = central + central_size;
    std::vector<std::string> matches;
    unsigned rom_entries = 0;
    for (unsigned index = 0; index < count; ++index) {
        if (central > central_end || central_end - central < 46 ||
            u32(data, central) != 0x02014b50U)
            throw std::runtime_error("Invalid ZIP entry.");
        auto flags = u16(data, central + 8), method = u16(data, central + 10);
        auto crc = u32(data, central + 16), compressed = u32(data, central + 20),
             expanded = u32(data, central + 24);
        auto name_size = u16(data, central + 28), extra_size = u16(data, central + 30),
             comment_size = u16(data, central + 32);
        size_t record = 46U + name_size + extra_size + comment_size;
        if (record > central_end - central)
            throw std::runtime_error("Truncated ZIP entry.");
        std::string name(reinterpret_cast<const char *>(data.data() + central + 46), name_size);
        auto local = static_cast<size_t>(u32(data, central + 42));
        central += record;
        if (name.empty() || name.back() == '/' || !rom_name(name))
            continue;
        if (++rom_entries > 1 && single_rom)
            throw std::runtime_error("ZIP contains more than one ROM.");
        if (expanded > 16U * 1024 * 1024)
            continue;
        if ((flags & 1U) != 0 || (method != 0 && method != 8))
            throw std::runtime_error("Encrypted or unsupported ROM ZIP entry.");
        if (local > data.size() || data.size() - local < 30 || u32(data, local) != 0x04034b50U)
            throw std::runtime_error("Invalid ZIP local header.");
        auto local_name = u16(data, local + 26), local_extra = u16(data, local + 28);
        size_t begin = local + 30U + local_name + local_extra;
        if (begin > data.size() || compressed > data.size() - begin || begin + compressed > eocd)
            throw std::runtime_error("Truncated ROM ZIP data.");
        if (local_name != name_size ||
            std::string(reinterpret_cast<const char *>(data.data() + local + 30), local_name) !=
                name ||
            u16(data, local + 8) != method)
            throw std::runtime_error("ZIP entry headers disagree.");
        std::vector<unsigned char> decoded(expanded);
        if (method == 0) {
            if (compressed != expanded)
                throw std::runtime_error("Invalid stored ROM entry.");
            std::copy_n(data.begin() + begin, expanded, decoded.begin());
        } else {
            if (compressed > static_cast<uint32_t>(INT32_MAX) ||
                expanded > static_cast<uint32_t>(INT32_MAX))
                throw std::runtime_error("ROM entry is too large.");
            int n = stbi_zlib_decode_noheader_buffer(
                reinterpret_cast<char *>(decoded.data()), static_cast<int>(expanded),
                reinterpret_cast<const char *>(data.data() + begin), static_cast<int>(compressed));
            if (n < 0 || static_cast<uint32_t>(n) != expanded)
                throw std::runtime_error("Could not decompress ROM ZIP entry.");
        }
        if (crc32(decoded.data(), decoded.size()) != crc)
            throw std::runtime_error("ROM ZIP CRC mismatch.");
        if (sha1_bytes(decoded.data(), decoded.size()) == expected) {
            matches.push_back(name);
            if (contents)
                *contents = std::move(decoded);
        }
    }
    if (central != central_end)
        throw std::runtime_error("Invalid ZIP directory length.");
    if (matches.size() != 1)
        throw std::runtime_error("ZIP must contain exactly one ROM matching this profile.");
    return matches.front();
}

std::string verify_console_rom(const fs::path &path, const std::string &sha1) {
    return inspect_rom(path, sha1, nullptr);
}

std::string verify_console_single_rom(const fs::path &path, const std::string &sha1) {
    return inspect_rom(path, sha1, nullptr, true);
}

void copy_console_rom(const fs::path &path, const std::string &sha1, const fs::path &destination) {
    std::vector<unsigned char> data;
    inspect_rom(path, sha1, &data);
    if (fs::exists(fs::symlink_status(destination)))
        throw std::runtime_error("Session ROM already exists.");
    std::ofstream out(destination, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!out)
        throw std::runtime_error("Cannot write session ROM.");
}
} // namespace cli
