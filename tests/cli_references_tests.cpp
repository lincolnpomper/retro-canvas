#include "references.hpp"
#include <nlohmann/json.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace {
void write(const fs::path &path, const std::string &value) {
    std::ofstream out(path);
    out << value;
    if (!out)
        throw std::runtime_error("Cannot write test fixture");
}

Json read(const fs::path &path) {
    std::ifstream in(path);
    return Json::parse(in);
}
#ifndef _WIN32
std::string quote(const fs::path &path) {
    std::string s = "'";
    for (auto c : path.string())
        s += c == '\'' ? "'\\''" : std::string(1, c);
    return s + "'";
}
#endif
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro references test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(root / "refs/sub");
        write(root / "refs/sub/file.txt", "abc");
        Json entry = {
            {"path", "sub/file.txt"},
            {"sha256", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"}};
        Json source = {{"repository", "https://github.com/example/repo"},
                       {"revision", "abc123"},
                       {"directory", "refs"},
                       {"files", Json::array({entry})}};
        Json manifest = {{"sources", Json::array({source})}};
        write(root / "sources.json", manifest.dump(2));
        auto result = cli::memory_references(root, true);
        if (result.files != 1 || result.bytes != 3 || result.repositories != 1)
            throw std::runtime_error("verification result mismatch");
        write(root / "refs/sub/file.txt", "changed");
        bool rejected = false;
        try {
            cli::memory_references(root, true);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("checksum mismatch accepted");
#ifndef _WIN32
        auto payload = root / "payload";
        write(payload, "abc");
        auto fake = root / "fake curl";
        write(fake, "#!/bin/sh\nwhile [ \"$#\" -gt 0 ]; do if [ \"$1\" = --output ]; then cp " +
                        quote(payload) + " \"$2\"; exit 0; fi; shift; done; exit 1\n");
        fs::permissions(fake, fs::perms::owner_all);
        result = cli::memory_references(root, false, fake);
        if (result.files != 1 || cli::memory_references(root, true).bytes != 3)
            throw std::runtime_error("download or manifest update failed");
        auto updated = read(root / "sources.json");
        if (updated["sources"][0]["files"][0]["bytes"] != 3)
            throw std::runtime_error("download byte count missing");
        write(payload, "wrong");
        bool mismatch = false;
        try {
            cli::memory_references(root, false, fake);
        } catch (const std::exception &) {
            mismatch = true;
        }
        if (!mismatch || cli::memory_references(root, true).bytes != 3)
            throw std::runtime_error("failed download replaced verified data");
#endif
        manifest["sources"][0]["files"][0]["path"] = "../escape";
        write(root / "sources.json", manifest.dump(2));
        bool escaped = false;
        try {
            cli::memory_references(root, true);
        } catch (const std::exception &) {
            escaped = true;
        }
        if (!escaped)
            throw std::runtime_error("unsafe path accepted");
        fs::remove_all(root);
        std::cout << "PASS: native reference checksums, simulated downloads and safe paths\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
