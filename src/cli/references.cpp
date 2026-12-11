#include "references.hpp"
#include "process.hpp"
#include "sha256.hpp"
#include <nlohmann/json.hpp>
#include <chrono>
#include <cctype>
#include <fstream>
#include <regex>
#include <set>
#include <stdexcept>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace cli {
namespace {
struct Scratch {
    fs::path path;

    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

fs::path relative(const std::string &value) {
    fs::path path = fs::u8path(value);
    if (value.empty() || path.is_absolute() || path.has_root_name())
        throw std::runtime_error("Reference path must be relative.");
    for (const auto &part : path)
        if (part == ".." || part == ".")
            throw std::runtime_error("Reference path cannot contain . or ..");
    return path;
}

void inside(const fs::path &root, const fs::path &target) {
    auto path = fs::weakly_canonical(target);
    auto rel = path.lexically_relative(root);
    if (rel.empty() || *rel.begin() == "..")
        throw std::runtime_error("Reference path escapes the selected directory.");
}

std::string encode(const std::string &path) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : path) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
            out += static_cast<char>(c);
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

void replace(const fs::path &source, const fs::path &destination) {
#ifdef _WIN32
    if (!MoveFileExW(source.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Could not update " + destination.string());
#else
    fs::rename(source, destination);
#endif
}
} // namespace

ReferenceResult memory_references(const fs::path &directory, bool verify, const fs::path &curl) {
    auto root = fs::canonical(directory);
    if (!fs::is_directory(root))
        throw std::runtime_error("Reference directory not found.");
    auto manifest_file = root / "sources.json";
    if (fs::is_symlink(manifest_file))
        throw std::runtime_error("Reference manifest must not be a symlink.");
    std::ifstream in(manifest_file);
    if (!in)
        throw std::runtime_error("Cannot read " + manifest_file.string());
    auto manifest = Json::parse(in);
    if (!manifest.at("sources").is_array())
        throw std::runtime_error("Invalid references manifest.");
    Scratch scratch;
    if (!verify) {
        for (int i = 0; i < 100; ++i) {
            scratch.path =
                root /
                (".retro-references-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
                 std::to_string(i));
            if (fs::create_directory(scratch.path))
                break;
            scratch.path.clear();
        }
        if (scratch.path.empty())
            throw std::runtime_error("Cannot create reference download directory.");
    }

    struct Download {
        fs::path staged, target;
    };

    std::vector<Download> pending;
    std::set<fs::path> targets;
    std::set<std::string> repositories;
    ReferenceResult result;
    for (auto &source : manifest.at("sources")) {
        auto repo = source.at("repository").get<std::string>(),
             revision = source.at("revision").get<std::string>();
        const std::string prefix = "https://github.com/";
        if (repo.rfind(prefix, 0) != 0 ||
            !std::regex_match(repo.substr(prefix.size()),
                              std::regex("[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+")))
            throw std::runtime_error("Invalid GitHub repository.");
        if (!std::regex_match(revision, std::regex("[A-Za-z0-9_.-]+")) || revision == "." ||
            revision == "..")
            throw std::runtime_error("Invalid reference revision.");
        repositories.insert(repo);
        auto source_dir = relative(source.at("directory").get<std::string>());
        if (!source.at("files").is_array())
            throw std::runtime_error("Invalid reference files list.");
        for (auto &entry : source.at("files")) {
            auto name = entry.at("path").get<std::string>();
            auto rel = relative(name);
            auto target = root / source_dir / rel;
            inside(root, target);
            if (!targets.insert(target.lexically_normal()).second)
                throw std::runtime_error("Duplicate reference destination: " + target.string());
            std::string expected = entry.value("sha256", std::string());
            if (!expected.empty() && !std::regex_match(expected, std::regex("[0-9a-f]{64}")))
                throw std::runtime_error("Invalid reference checksum.");
            fs::path file = target;
            if (!verify) {
                file = scratch.path / std::to_string(result.files);
                auto url = "https://raw.githubusercontent.com/" + repo.substr(prefix.size()) + "/" +
                           revision + "/" + encode(name);
                int status = 1;
                for (int attempt = 0; attempt < 3; ++attempt) {
                    status = run_process({curl.u8string(), "--fail", "--silent", "--show-error",
                                          "--location", "--max-time", "45", "--user-agent",
                                          "retro-canvas-memory-references", "--output",
                                          file.u8string(), url});
                    if (status == 0)
                        break;
                    if (attempt < 2)
                        std::this_thread::sleep_for(std::chrono::seconds(attempt + 1));
                }
                if (status != 0)
                    throw std::runtime_error("Reference download failed: " + url);
            } else if (expected.empty())
                throw std::runtime_error("Missing checksum: " + target.string());
            auto hash = sha256_file(file);
            if (!expected.empty() && expected != hash)
                throw std::runtime_error("Checksum mismatch: " + target.string());
            auto bytes = fs::file_size(file);
            ++result.files;
            result.bytes += bytes;
            if (!verify) {
                entry["sha256"] = hash;
                entry["bytes"] = bytes;
                pending.push_back({file, target});
            }
        }
    }
    result.repositories = repositories.size();
    if (!verify) {
        for (const auto &item : pending) {
            fs::create_directories(item.target.parent_path());
            inside(root, item.target);
            auto temporary =
                item.target.parent_path() /
                (".retro-reference-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            try {
                fs::copy_file(item.staged, temporary);
                replace(temporary, item.target);
            } catch (...) {
                std::error_code ignored;
                fs::remove(temporary, ignored);
                throw;
            }
        }
        auto temporary =
            root /
            (".retro-sources-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
        try {
            std::ofstream out(temporary);
            out << manifest.dump(2) << '\n';
            out.close();
            if (!out)
                throw std::runtime_error("Cannot write reference manifest.");
            replace(temporary, manifest_file);
        } catch (...) {
            std::error_code ignored;
            fs::remove(temporary, ignored);
            throw;
        }
    }
    return result;
}
} // namespace cli
