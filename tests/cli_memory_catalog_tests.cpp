#include "memory_catalog.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

int main() {
    auto temp = fs::temp_directory_path() /
                ("retro-memory-test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        std::ifstream expected(fs::path(TEST_SOURCE_DIR) / "tests/fixtures/memory-catalog.md");
        std::string text((std::istreambuf_iterator<char>(expected)), {});
        if (!expected.eof() && expected.fail())
            throw std::runtime_error("Could not read reference catalog");
        if (cli::memory_catalog(TEST_SOURCE_DIR) != text)
            throw std::runtime_error("Native catalog differs from the reference");
        fs::create_directories(temp / "profile/gba/unknown");
        {
            std::ofstream out(temp / "profile/gba/unknown/profile.json");
            out << R"({"id":"gba-unknown","design_only":true})";
        }
        if (cli::memory_catalog(temp).find("unknown") != std::string::npos)
            throw std::runtime_error("Design-only profile was included");
        {
            std::ofstream out(temp / "profile/gba/unknown/profile.json");
            out << R"({"id":"gba-unknown"})";
        }
        bool rejected = false;
        try {
            cli::memory_catalog(temp);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("Unsupported catalog profile was accepted");
        fs::remove_all(temp);
        std::cout << "PASS: native memory catalog and unsupported profiles\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(temp);
        return 1;
    }
}
