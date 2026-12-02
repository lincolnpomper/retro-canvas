#define NOMINMAX
#include <windows.h>
#include "workspace_create.hpp"
#include <stdexcept>
#include <string>
#include <fstream>
#include <nlohmann/json.hpp>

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
        if (!MoveFileExW(stage.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Could not finish creating the workspace; the destination may already exist.");
    } catch (...) {
        std::error_code ignored; fs::remove_all(stage, ignored); throw;
    }
}
