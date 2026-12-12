#include "console_rom.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
namespace fs = std::filesystem;

namespace {
void u16(std::vector<unsigned char> &v, uint16_t n) {
    v.push_back(static_cast<unsigned char>(n));
    v.push_back(static_cast<unsigned char>(n >> 8));
}

void u32(std::vector<unsigned char> &v, uint32_t n) {
    u16(v, static_cast<uint16_t>(n));
    u16(v, static_cast<uint16_t>(n >> 16));
}

void zip(const fs::path &path, const std::vector<std::string> &names, bool deflated = false,
         bool corrupt = false) {
    std::vector<unsigned char> out, central;
    const std::vector<unsigned char> content =
        deflated ? std::vector<unsigned char>{0x4b, 0x4c, 0x4a, 0x06, 0x00}
                 : std::vector<unsigned char>{'a', 'b', 'c'};
    for (const auto &name : names) {
        auto offset = static_cast<uint32_t>(out.size());
        auto method = static_cast<uint16_t>(deflated ? 8 : 0);
        uint32_t crc = 0x352441c2U + (corrupt ? 1U : 0U);
        u32(out, 0x04034b50);
        u16(out, 20);
        u16(out, 0);
        u16(out, method);
        u16(out, 0);
        u16(out, 0);
        u32(out, crc);
        u32(out, content.size());
        u32(out, 3);
        u16(out, name.size());
        u16(out, 0);
        out.insert(out.end(), name.begin(), name.end());
        out.insert(out.end(), content.begin(), content.end());
        u32(central, 0x02014b50);
        u16(central, 20);
        u16(central, 20);
        u16(central, 0);
        u16(central, method);
        u16(central, 0);
        u16(central, 0);
        u32(central, crc);
        u32(central, content.size());
        u32(central, 3);
        u16(central, name.size());
        u16(central, 0);
        u16(central, 0);
        u16(central, 0);
        u16(central, 0);
        u32(central, 0);
        u32(central, offset);
        central.insert(central.end(), name.begin(), name.end());
    }
    auto start = static_cast<uint32_t>(out.size());
    out.insert(out.end(), central.begin(), central.end());
    u32(out, 0x06054b50);
    u16(out, 0);
    u16(out, 0);
    u16(out, names.size());
    u16(out, names.size());
    u32(out, central.size());
    u32(out, start);
    u16(out, 0);
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(out.data()),
               static_cast<std::streamsize>(out.size()));
    if (!file)
        throw std::runtime_error("Cannot create ZIP fixture");
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-console-rom-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root);
        auto rom = root / "wrong name.gba", archive = root / "ROM with spaces.zip";
        {
            std::ofstream(rom, std::ios::binary) << "abc";
        }
        const std::string hash = "a9993e364706816aba3e25717850c26c9cd0d89d";
        if (!cli::verify_console_rom(rom, hash).empty())
            throw std::runtime_error("Uncompressed ROM result incorrect");
        for (bool deflated : {false, true}) {
            zip(archive, {"Some Game (USA).gba"}, deflated);
            if (cli::verify_console_rom(archive, hash) != "Some Game (USA).gba")
                throw std::runtime_error("ZIP ROM mismatch");
            if (cli::verify_console_single_rom(archive, hash) != "Some Game (USA).gba")
                throw std::runtime_error("single ZIP ROM mismatch");
            auto dest = root / (deflated ? "deflated.gba" : "stored.gba");
            cli::copy_console_rom(archive, hash, dest);
            std::ifstream input(dest, std::ios::binary);
            std::string value((std::istreambuf_iterator<char>(input)), {});
            if (value != "abc")
                throw std::runtime_error("Extracted ROM differs");
            bool failed = false;
            try {
                cli::copy_console_rom(rom, hash, dest);
            } catch (const std::exception &) {
                failed = true;
            }
            if (!failed)
                throw std::runtime_error("Session ROM was overwritten");
        }
        auto reject = [&](const fs::path &file, const std::string &expected) {
            bool failed = false;
            try {
                cli::verify_console_rom(file, expected);
            } catch (const std::exception &) {
                failed = true;
            }
            if (!failed)
                throw std::runtime_error("Invalid ROM or ZIP accepted");
        };
        reject(rom, std::string(40, '0'));
        reject(archive, std::string(40, '0'));
        zip(archive, {"one.gba", "two.sfc"});
        reject(archive, hash);
        try {
            cli::verify_console_single_rom(archive, hash);
            throw std::runtime_error("multiple ROMs accepted for a normal session");
        } catch (const std::runtime_error &e) {
            if (std::string(e.what()).find("more than one ROM") == std::string::npos)
                throw;
        }
        zip(archive, {"one.gba"}, false, true);
        reject(archive, hash);
        {
            std::ofstream out(archive, std::ios::binary);
            out << "truncated";
        }
        reject(archive, hash);
        fs::remove_all(root);
        std::cout << "PASS: raw and ZIP ROM hashes, deflate, CRC and ambiguous archives\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
