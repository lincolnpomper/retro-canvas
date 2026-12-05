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

WorkspaceTemplate::WorkspaceTemplate(const fs::path& source, const std::string& expectedContent) {
    if (expectedContent.empty()) { directory_ = source; return; }
    if (!source.is_absolute() || !fs::is_regular_file(source) || reparse(source) ||
        expectedContent.size() != 64 || expectedContent.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw std::runtime_error("The packaged workspace template is invalid.");
    wchar_t temp[MAX_PATH + 1]{};
    DWORD length = GetTempPathW(MAX_PATH, temp);
    if (!length || length >= MAX_PATH) throw std::runtime_error("Cannot locate a temporary folder for the workspace template.");
    for (unsigned i = 0; i < 100; ++i) {
        directory_ = fs::path(temp) / (L"retro-canvas-template-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i));
        if (CreateDirectoryW(directory_.c_str(), nullptr)) { temporary_ = true; break; }
        if (GetLastError() != ERROR_ALREADY_EXISTS) throw std::runtime_error("Cannot create a temporary workspace template.");
    }
    if (!temporary_) throw std::runtime_error("Cannot create a temporary workspace template.");
    try {
        wchar_t system[MAX_PATH + 1]{};
        length = GetSystemDirectoryW(system, MAX_PATH);
        if (!length || length >= MAX_PATH) throw std::runtime_error("Cannot locate the Windows archive tool.");
        const auto tar = fs::path(system) / L"tar.exe";
        std::wstring command = L"\"" + tar.wstring() + L"\" -xf \"" + source.wstring() + L"\" -C \"" + directory_.wstring() + L"\"";
        STARTUPINFOW startup{}; startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(tar.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
            throw std::runtime_error("Cannot start the Windows archive tool.");
        CloseHandle(process.hThread);
        const auto waited = WaitForSingleObject(process.hProcess, INFINITE);
        DWORD code = 1;
        const bool ok = waited == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &code) && code == 0;
        CloseHandle(process.hProcess);
        if (!ok || !validDesignerWorkspace(directory_) || workspaceContentId(directory_) != expectedContent)
            throw std::runtime_error("The packaged workspace template could not be verified.");
    } catch (...) {
        std::error_code ignored; fs::remove_all(directory_, ignored); temporary_ = false; throw;
    }
}

WorkspaceTemplate::~WorkspaceTemplate() {
    if (temporary_) { std::error_code ignored; fs::remove_all(directory_, ignored); }
}

bool workspaceUpdateAvailable(const fs::path& source, const fs::path& workspace) {
    return workspaceUpdateAvailableForContent(workspaceContentId(source), workspace);
}

bool workspaceUpdateAvailableForContent(const std::string& id, const fs::path& workspace) {
    if (!validDesignerWorkspace(workspace)) throw std::runtime_error("The selected workspace is invalid.");
    {
        std::ifstream dismissed(workspace / L".retro-canvas-dismissed-update.json", std::ios::binary);
        try {
            auto decision = nlohmann::json::parse(dismissed);
            if (decision.value("version", 0) == 1 && decision.value("content", "") == id) return false;
        } catch (...) { /* Missing or invalid decision must not hide an update. */ }
    }
    std::ifstream input(workspace / L".retro-canvas-workspace.json", std::ios::binary);
    if (!input) return true;
    try {
        const auto marker = nlohmann::json::parse(input);
        return marker.value("type", "") != "retro-canvas-workspace" || marker.value("version", 0) != 1 || marker.value("content", "") != id;
    } catch (...) { return true; }
}

void dismissWorkspaceUpdate(const std::string& id, const fs::path& workspace) {
    if (!validDesignerWorkspace(workspace) || id.size() != 64 || id.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw std::runtime_error("Cannot remember the workspace update decision.");
    const auto destination = workspace / L".retro-canvas-dismissed-update.json";
    fs::path temporary;
    HANDLE file = INVALID_HANDLE_VALUE;
    for (unsigned i = 0; i < 100; ++i) {
        temporary = workspace / (L".retro-canvas-dismissed-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i) + L".tmp");
        file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (file != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_FILE_EXISTS) throw std::runtime_error("Cannot save the workspace update decision.");
    }
    if (file == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot save the workspace update decision.");
    const auto data = nlohmann::json{{"version", 1}, {"content", id}}.dump();
    DWORD written = 0;
    const bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) && written == data.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok || !MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str());
        throw std::runtime_error("Cannot save the workspace update decision.");
    }
}

namespace {
constexpr const wchar_t* journalName = L".retro-canvas-update.json";
constexpr const wchar_t* managedItems[] = {L"profile", L"workshop", L".retro-canvas-workspace.json"};

struct UpdateLock {
    HANDLE handle;
    explicit UpdateLock(const fs::path& workspace) : handle(CreateFileW((workspace / L".retro-canvas-update.lock").c_str(),
        GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)) {
        if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("Another workspace update is running or the update lock is unavailable.");
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(handle, &info) || (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
            CloseHandle(handle); handle = INVALID_HANDLE_VALUE; throw std::runtime_error("Invalid workspace update lock.");
        }
    }
    ~UpdateLock() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
};

bool recoverUpdate(const fs::path& workspace) {
    const auto journalPath = workspace / journalName;
    if (!fs::exists(journalPath)) return false;
    if (reparse(journalPath) || !fs::is_regular_file(journalPath)) throw std::runtime_error("Invalid workspace recovery journal.");
    nlohmann::json journal;
    try { std::ifstream input(journalPath, std::ios::binary); journal = nlohmann::json::parse(input); }
    catch (...) { throw std::runtime_error("Cannot read workspace recovery journal; previous files remain in .retro-canvas-backups."); }
    if (journal.value("version", 0) != 1 || !journal.contains("old") || !journal["old"].is_array() || journal["old"].size() != 3)
        throw std::runtime_error("Invalid workspace recovery journal.");
    for (const auto& item : journal["old"])
        if (!item.is_boolean()) throw std::runtime_error("Invalid workspace recovery journal.");
    const auto backupName = fs::u8path(journal.at("backup").get<std::string>());
    const auto backupText = backupName.wstring();
    if (backupName != backupName.filename() || backupText.rfind(L".retro-canvas-update-", 0) != 0)
        throw std::runtime_error("Invalid workspace recovery backup name.");
    const auto backupRoot = workspace / L".retro-canvas-backups";
    if (reparse(backupRoot) || !fs::is_directory(backupRoot)) throw std::runtime_error("Invalid workspace backup folder.");
    const auto backup = backupRoot / backupName;
    if (reparse(backup) || !fs::is_directory(backup)) throw std::runtime_error("Workspace recovery backup is unavailable.");
    const auto displaced = backup / L"interrupted-new";
    if (fs::exists(displaced) && (reparse(displaced) || !fs::is_directory(displaced))) throw std::runtime_error("Invalid workspace recovery folder.");
    for (size_t i = 0; i < std::size(managedItems); ++i) {
        const bool hadOld = journal["old"][i].get<bool>();
        const auto name = managedItems[i];
        const auto target = workspace / name, saved = backup / name;
        if (fs::exists(saved)) {
            if (reparse(saved)) throw std::runtime_error("Workspace backup contains a linked managed item.");
            if (fs::exists(target)) {
                if (reparse(target)) throw std::runtime_error("Workspace recovery target is a link.");
                fs::create_directory(displaced);
                if (fs::exists(displaced / name)) throw std::runtime_error("Workspace recovery requires manual inspection of the backup.");
                fs::rename(target, displaced / name);
            }
            fs::rename(saved, target);
        } else if (hadOld && !fs::exists(target)) {
            throw std::runtime_error("Workspace recovery could not locate an original item in the backup.");
        } else if (!hadOld && fs::exists(target)) {
            if (reparse(target)) throw std::runtime_error("Workspace recovery target is a link.");
            fs::create_directory(displaced);
            if (fs::exists(displaced / name)) throw std::runtime_error("Workspace recovery requires manual inspection of the backup.");
            fs::rename(target, displaced / name);
        }
    }
    if (!DeleteFileW(journalPath.c_str())) throw std::runtime_error("Could not finish workspace recovery.");
    return true;
}
}

bool recoverDesignerWorkspace(const fs::path& workspace) {
    if (!workspace.is_absolute() || !fs::is_directory(workspace) || reparse(workspace)) throw std::runtime_error("Workspace must be a regular folder.");
    if (!fs::exists(workspace / journalName)) return false;
    UpdateLock lock(workspace);
    return recoverUpdate(workspace);
}

void updateDesignerWorkspace(const fs::path& source, const fs::path& workspace) {
    if (!workspace.is_absolute() || reparse(workspace) || !validDesignerWorkspace(workspace)) throw std::runtime_error("Workspace must be a regular valid folder.");
    UpdateLock lock(workspace);
    if (recoverUpdate(workspace)) throw std::runtime_error("An interrupted workspace update was restored. Please try updating again.");
    const auto backups = workspace / L".retro-canvas-backups";
    if (fs::exists(backups) && (reparse(backups) || !fs::is_directory(backups))) throw std::runtime_error("Workspace backup location is not a regular folder.");
    const auto stage = workspace.parent_path() / (L".retro-canvas-update-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    createDesignerWorkspace(source, stage);
    fs::create_directories(backups);
    const auto backup = backups / stage.filename();
    if (!fs::create_directory(backup)) { fs::remove_all(stage); throw std::runtime_error("Cannot create workspace backup."); }
    nlohmann::json old = nlohmann::json::array();
    for (const auto* name : managedItems) old.push_back(fs::exists(workspace / name));
    const auto backupUtf8 = backup.filename().u8string();
    const auto journal = nlohmann::json{{"version", 1}, {"backup", std::string(backupUtf8.begin(), backupUtf8.end())}, {"old", old}}.dump();
    const auto journalPath = workspace / journalName;
    HANDLE file = CreateFileW(journalPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (file == INVALID_HANDLE_VALUE) { fs::remove_all(stage); throw std::runtime_error("Could not create workspace recovery journal."); }
    DWORD written = 0;
    const bool journalWritten = WriteFile(file, journal.data(), static_cast<DWORD>(journal.size()), &written, nullptr) && written == journal.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (!journalWritten) { DeleteFileW(journalPath.c_str()); fs::remove_all(stage); throw std::runtime_error("Could not write workspace recovery journal."); }
    try {
        for (auto name : managedItems) {
            const auto target = workspace / name;
            if (fs::exists(target)) {
                if (reparse(target)) throw std::runtime_error("Managed workspace item is a link.");
                fs::rename(target, backup / name);
            }
            fs::rename(stage / name, target);
        }
    } catch (...) {
        bool restored = true;
        try { recoverUpdate(workspace); } catch (...) { restored = false; }
        std::error_code ec; fs::remove_all(stage, ec);
        if (!restored) throw std::runtime_error("Workspace update failed and recovery was incomplete. Restore files from .retro-canvas-backups.");
        throw;
    }
    if (!DeleteFileW(journalPath.c_str())) throw std::runtime_error("Could not finish workspace update; recovery will run on the next launch.");
    std::error_code ec; fs::remove_all(stage, ec);
}
