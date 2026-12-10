#include "console_install.hpp"
#include "process.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

int main(int argc, char **argv) {
    try {
#if !defined(__linux__)
        (void)argc;
        (void)argv;
        throw std::runtime_error("The console installer runs on Linux only.");
#else
        if (argc != 2)
            throw std::runtime_error("Usage: retro-canvas-console-installer STAGING_DIRECTORY");
        const fs::path staging = fs::absolute(argv[1]);
        if (fs::is_symlink(fs::symlink_status(staging)) || !fs::is_directory(staging) ||
            fs::is_symlink(fs::symlink_status(staging / "request.json")))
            throw std::runtime_error("Invalid staging directory.");
        std::ifstream input(staging / "request.json");
        if (!input)
            throw std::runtime_error("Cannot read deployment request.");
        auto request = companion::Json::parse(input);
        cli::install_console_transaction(
            staging / "payload", request, "/storage",
            [](const fs::path &binary, const fs::path &layout) {
                if (cli::run_process({binary.string(), "--validate-layout", layout.string()}) != 0)
                    throw std::runtime_error("The installed renderer rejected the layout.");
            });
        std::cout << "Console Port installed for " << request.at("title").get<std::string>()
                  << ".\n";
        return 0;
#endif
    } catch (const std::exception &e) {
        std::cerr << "Console installation failed: " << e.what() << '\n';
        return 1;
    }
}
