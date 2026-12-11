#include "format.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

int main() {
    auto root = fs::temp_directory_path() /
                ("retro format test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root / "src/nested folder");
        {
            std::ofstream(root / "src/nested folder/a.cpp") << "int x;\n";
            std::ofstream(root / "src/b.hpp") << "#pragma once\n";
            std::ofstream(root / "src/ignore.txt") << "ignore";
        }
#ifdef _WIN32
        // Windows process handling requires a real Windows integration test.
        auto formatter = fs::path("missing-retro-test-formatter.exe");
        bool rejected = false;
        try {
            cli::format_cpp(root, true, formatter);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("missing formatter accepted");
#else
        auto log = root / "calls";
        auto formatter = root / "fake formatter";
        auto quote = [](const fs::path &p) {
            std::string s = "'";
            for (auto c : p.string())
                s += c == '\'' ? "'\\''" : std::string(1, c);
            return s + "'";
        };
        {
            std::ofstream out(formatter);
            out << "#!/bin/sh\nprintf '%s\\n' \"$@\" >> " << quote(log) << "\n";
        }
        fs::permissions(formatter, fs::perms::owner_all);
        if (cli::format_cpp(root, true, formatter) != 2)
            throw std::runtime_error("wrong number of C++ files");
        std::ifstream input(log);
        std::string all((std::istreambuf_iterator<char>(input)), {});
        if (all.find("--dry-run") == std::string::npos ||
            all.find("--Werror") == std::string::npos ||
            all.find("nested folder/a.cpp") == std::string::npos ||
            all.find("ignore.txt") != std::string::npos)
            throw std::runtime_error("incorrect format arguments");
#endif
        fs::remove_all(root);
        std::cout << "PASS: native formatter discovery and arguments\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
