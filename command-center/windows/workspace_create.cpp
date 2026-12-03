#define NOMINMAX
#include <windows.h>
#include "workspace_create.hpp"
#include <stdexcept>
#include <string>
#include <fstream>
#include <nlohmann/json.hpp>
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <iomanip>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;
namespace {
bool reparse(const fs::path& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) throw std::runtime_error("Cannot inspect workspace source.");
    return (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}
void copyTree(const fs::path& source, const fs::path& target) {
    if (reparse(source) || !fs::is_directory(source)) throw std::runtime_error("Workspace source must be a regular directory.");
    fs::create_directory(target);
    for (const auto& entry : fs::recursive_directory_iterator(source)) {
        if (reparse(entry.path())) throw std::runtime_error("Workspace source contains a link or reparse point.");
        const auto output = target / entry.path().lexically_relative(source);
        if (entry.is_directory()) fs::create_directory(output);
        else if (entry.is_regular_file()) fs::copy_file(entry.path(), output);
        else throw std::runtime_error("Workspace source contains an unsupported item.");
    }
}
}
bool validDesignerWorkspace(const fs::path& path) {
    std::error_code ec;
    if (!fs::is_regular_file(path / L"profile/index.json", ec)) return false;
    try {
        std::ifstream input(path / L"profile/index.json");
        auto index = nlohmann::json::parse(input);
        return index.is_object() && index.contains("profiles") && index["profiles"].is_object();
    } catch (...) { return false; }
}
void createDesignerWorkspace(const fs::path& source, const fs::path& destination) {
    if (!source.is_absolute() || !destination.is_absolute() || destination.filename().empty() ||
        destination.filename() == L"." || destination.filename() == L"..")
        throw std::runtime_error("Workspace paths must be absolute and name a folder.");
    const auto parent = destination.parent_path();
    if (!fs::is_directory(parent) || reparse(parent)) throw std::runtime_error("The workspace parent must be an existing regular folder.");
    if (!fs::is_regular_file(source / L"profile/index.json") || !fs::is_directory(source / L"workshop/sample-data"))
        throw std::runtime_error("The development workspace is missing required game resources.");
    const auto sourcePath = fs::weakly_canonical(source).wstring();
    auto parentPath = fs::weakly_canonical(parent).wstring();
    if (parentPath.size() >= sourcePath.size() &&
        CompareStringOrdinal(parentPath.c_str(), static_cast<int>(sourcePath.size()), sourcePath.c_str(), static_cast<int>(sourcePath.size()), TRUE) == CSTR_EQUAL &&
        (parentPath.size() == sourcePath.size() || parentPath[sourcePath.size()] == L'\\'))
        throw std::runtime_error("Create the workspace outside the development repository.");
    const DWORD existing = GetFileAttributesW(destination.c_str());
    if (existing != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND)
        throw std::runtime_error("The workspace destination already exists or cannot be checked.");
    fs::path stage;
    for (unsigned i = 0; i < 100; ++i) {
        auto candidate = parent / (L".retro-canvas-stage-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i));
        if (CreateDirectoryW(candidate.c_str(), nullptr)) { stage = candidate; break; }
        if (GetLastError() != ERROR_ALREADY_EXISTS) throw std::runtime_error("Could not create a workspace staging folder.");
    }
    if (stage.empty()) throw std::runtime_error("Could not allocate a workspace staging folder.");
    try {
        copyTree(source / L"profile", stage / L"profile");
        copyTree(source / L"workshop", stage / L"workshop");
        for (const auto* name : {L"layout-projects", L"testing", L"screenshots"}) fs::create_directory(stage / name);
        std::ofstream marker(stage / L".retro-canvas-workspace.json", std::ios::binary);
        marker << nlohmann::json({{"type", "retro-canvas-workspace"}, {"version", 1}, {"content", workspaceContentId(stage)}}).dump(2);
        marker.close();
        if (!marker) throw std::runtime_error("Could not write workspace marker.");
        if (!MoveFileExW(stage.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Could not finish creating the workspace; the destination may already exist.");
    } catch (...) {
        std::error_code ignored; fs::remove_all(stage, ignored); throw;
    }
}

namespace {
class WorkspaceHash {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
public:
    WorkspaceHash() {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) throw std::runtime_error("Cannot initialize workspace hash.");
        if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0); throw std::runtime_error("Cannot create workspace hash.");
        }
    }
    ~WorkspaceHash() { BCryptDestroyHash(hash); BCryptCloseAlgorithmProvider(algorithm, 0); }
    void add(const void* data, size_t size) {
        if (size && BCryptHashData(hash, (PUCHAR)data, static_cast<ULONG>(size), 0) < 0) throw std::runtime_error("Cannot hash workspace template.");
    }
    std::array<unsigned char, 32> finish() {
        std::array<unsigned char, 32> result{};
        if (BCryptFinishHash(hash, result.data(), static_cast<ULONG>(result.size()), 0) < 0) throw std::runtime_error("Cannot finish workspace hash.");
        return result;
    }
};
}

std::string workspaceContentId(const fs::path& source) {
    std::vector<fs::path> files;
    for (auto name : {L"profile", L"workshop"}) {
        const auto dir = source / name;
        if (reparse(dir) || !fs::is_directory(dir)) throw std::runtime_error("Workspace template is invalid.");
        for (const auto& entry : fs::recursive_directory_iterator(dir)) {
            if (reparse(entry.path())) throw std::runtime_error("Workspace template contains a link.");
            if (entry.is_regular_file()) files.push_back(entry.path().lexically_relative(source));
            else if (!entry.is_directory()) throw std::runtime_error("Unsupported workspace template item.");
        }
    }
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.generic_u8string() < b.generic_u8string(); });
    WorkspaceHash total;
    for (const auto& relative : files) {
        const auto name = relative.generic_u8string(); total.add(name.data(), name.size()); const char zero = 0; total.add(&zero, 1);
        std::ifstream input(source / relative, std::ios::binary);
        if (!input) throw std::runtime_error("Cannot read workspace template file.");
        WorkspaceHash part; std::array<char, 65536> buffer{};
        while (input.read(buffer.data(), buffer.size()) || input.gcount()) part.add(buffer.data(), static_cast<size_t>(input.gcount()));
        if (input.bad()) throw std::runtime_error("Cannot read workspace template file.");
        const auto digest = part.finish(); total.add(digest.data(), digest.size());
    }
    const auto digest = total.finish(); std::ostringstream out;
    for (auto byte : digest) out << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(byte);
    return out.str();
}

bool workspaceUpdateAvailable(const fs::path& source, const fs::path& workspace) {
    return workspaceUpdateAvailableForContent(workspaceContentId(source), workspace);
}

bool workspaceUpdateAvailableForContent(const std::string& id, const fs::path& workspace) {
    if (!validDesignerWorkspace(workspace)) throw std::runtime_error("The selected workspace is invalid.");
    std::ifstream input(workspace / L".retro-canvas-workspace.json", std::ios::binary);
    if (!input) return true;
    try {
        const auto marker = nlohmann::json::parse(input);
        return marker.value("type", "") != "retro-canvas-workspace" || marker.value("version", 0) != 1 || marker.value("content", "") != id;
    } catch (...) { return true; }
}

void updateDesignerWorkspace(const fs::path& source, const fs::path& workspace) {
    if (!workspace.is_absolute() || reparse(workspace) || !validDesignerWorkspace(workspace)) throw std::runtime_error("Workspace must be a regular valid folder.");
    const auto backups = workspace / L".retro-canvas-backups";
    if (fs::exists(backups) && (reparse(backups) || !fs::is_directory(backups))) throw std::runtime_error("Workspace backup location is not a regular folder.");
    const auto stage = workspace.parent_path() / (L".retro-canvas-update-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    createDesignerWorkspace(source, stage);
    fs::create_directories(backups);
    const auto backup = backups / stage.filename();
    if (!fs::create_directory(backup)) { fs::remove_all(stage); throw std::runtime_error("Cannot create workspace backup."); }
    std::vector<fs::path> oldItems, newItems;
    try {
        for (auto name : {L"profile", L"workshop", L".retro-canvas-workspace.json"}) {
            const auto target = workspace / name;
            if (fs::exists(target)) {
                if (reparse(target)) throw std::runtime_error("Managed workspace item is a link.");
                fs::rename(target, backup / name); oldItems.emplace_back(name);
            }
            fs::rename(stage / name, target); newItems.emplace_back(name);
        }
    } catch (...) {
        bool restored = true;
        for (auto it = newItems.rbegin(); it != newItems.rend(); ++it) { std::error_code ec; fs::remove_all(workspace / *it, ec); if (ec) restored = false; }
        for (auto it = oldItems.rbegin(); it != oldItems.rend(); ++it) { std::error_code ec; fs::rename(backup / *it, workspace / *it, ec); if (ec) restored = false; }
        std::error_code ec; fs::remove_all(stage, ec);
        if (!restored) throw std::runtime_error("Workspace update failed and recovery was incomplete. Restore files from .retro-canvas-backups.");
        throw;
    }
    std::error_code ec; fs::remove_all(stage, ec);
}
