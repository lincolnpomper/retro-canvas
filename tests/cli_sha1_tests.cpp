#include "sha1.hpp"
#include "sha256.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

int main() {
    auto path = fs::temp_directory_path() /
                ("retro-sha1-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto check = [&](const std::string &value, const std::string &expected) {
            {
                std::ofstream out(path, std::ios::binary);
                out.write(value.data(), value.size());
            }
            if (cli::sha1_file(path) != expected)
                throw std::runtime_error("SHA-1 test vector mismatch");
        };
        check("", "da39a3ee5e6b4b0d3255bfef95601890afd80709");
        check("abc", "a9993e364706816aba3e25717850c26c9cd0d89d");
        if (cli::sha256_file(path) !=
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
            throw std::runtime_error("SHA-256 abc mismatch");
        check(std::string(56, 'a'), "c2db330f6083854c99d4b5bfb6e8f29f201be699");
        if (cli::sha256_file(path) !=
            "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a")
            throw std::runtime_error("SHA-256 padding mismatch");
        check(std::string(1000000, 'a'), "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
        if (cli::sha256_file(path) !=
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0")
            throw std::runtime_error("SHA-256 large file mismatch");
        fs::remove(path);
        std::cout << "PASS: streaming SHA-1 test vectors\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove(path);
        return 1;
    }
}
