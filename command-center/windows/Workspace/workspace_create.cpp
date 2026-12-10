#define NOMINMAX
#include "../localized_error.hpp"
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
bool reparse(const fs::path &path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
        throw LocalizedError("windows.errors.cannot_inspect_workspace_source");
    return (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

void copyTree(const fs::path &source, const fs::path &target) {
    if (reparse(source) || !fs::is_directory(source))
        throw LocalizedError("windows.errors.workspace_source_must_be_a_regular_directory");
    fs::create_directory(target);
    for (const auto &entry : fs::recursive_directory_iterator(source)) {
        if (reparse(entry.path()))
            throw LocalizedError(
                "windows.errors.workspace_source_contains_a_link_or_reparse_point");
        const auto output = target / entry.path().lexically_relative(source);
        if (entry.is_directory())
            fs::create_directory(output);
        else if (entry.is_regular_file())
            fs::copy_file(entry.path(), output);
        else
            throw LocalizedError("windows.errors.workspace_source_contains_an_unsupported_item");
    }
}

fs::path sampleDirectory(const fs::path &source) {
    const auto current = source / L"sample-data";
    if (fs::exists(current))
        return current;
    const auto legacy = source / L"workshop/sample-data";
    return fs::exists(legacy) ? legacy : current;
}
} // namespace

bool validDesignerWorkspace(const fs::path &path) {
    std::error_code ec;
    if (!fs::is_regular_file(path / L"profile/index.json", ec))
        return false;
    try {
        std::ifstream input(path / L"profile/index.json");
        auto index = nlohmann::json::parse(input);
        return index.is_object() && index.contains("profiles") && index["profiles"].is_object();
    } catch (...) {
        return false;
    }
}

void createDesignerWorkspace(const fs::path &source, const fs::path &destination) {
    if (!source.is_absolute() || !destination.is_absolute() || destination.filename().empty() ||
        destination.filename() == L"." || destination.filename() == L"..")
        throw LocalizedError("windows.errors.workspace_paths_must_be_absolute_and_name_a_folder");
    const auto parent = destination.parent_path();
    if (!fs::is_directory(parent) || reparse(parent))
        throw LocalizedError(
            "windows.errors.the_workspace_parent_must_be_an_existing_regular_folder");
    if (!fs::is_regular_file(source / L"profile/index.json") ||
        !fs::is_directory(sampleDirectory(source)))
        throw LocalizedError(
            "windows.errors.the_development_workspace_is_missing_required_game_resources");
    const auto sourcePath = fs::weakly_canonical(source).wstring();
    auto parentPath = fs::weakly_canonical(parent).wstring();
    if (parentPath.size() >= sourcePath.size() &&
        CompareStringOrdinal(parentPath.c_str(), static_cast<int>(sourcePath.size()),
                             sourcePath.c_str(), static_cast<int>(sourcePath.size()),
                             TRUE) == CSTR_EQUAL &&
        (parentPath.size() == sourcePath.size() || parentPath[sourcePath.size()] == L'\\'))
        throw LocalizedError(
            "windows.errors.create_the_workspace_outside_the_development_repository");
    const DWORD existing = GetFileAttributesW(destination.c_str());
    if (existing != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND)
        throw LocalizedError(
            "windows.errors.the_workspace_destination_already_exists_or_cannot_be_checked");
    fs::path stage;
    for (unsigned i = 0; i < 100; ++i) {
        auto candidate =
            parent / (L".retro-canvas-stage-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                      std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i));
        if (CreateDirectoryW(candidate.c_str(), nullptr)) {
            stage = candidate;
            break;
        }
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            throw LocalizedError("windows.errors.could_not_create_a_workspace_staging_folder");
    }
    if (stage.empty())
        throw LocalizedError("windows.errors.could_not_allocate_a_workspace_staging_folder");
    try {
        copyTree(source / L"profile", stage / L"profile");
        copyTree(sampleDirectory(source), stage / L"sample-data");
        for (const auto *name : {L"testing", L"screenshots"})
            fs::create_directory(stage / name);
        std::ofstream marker(stage / L".retro-canvas-workspace.json", std::ios::binary);
        marker << nlohmann::json({{"type", "retro-canvas-workspace"},
                                  {"version", 1},
                                  {"content", workspaceContentId(stage)}})
                      .dump(2);
        marker.close();
        if (!marker)
            throw LocalizedError("windows.errors.could_not_write_workspace_marker");
        if (!MoveFileExW(stage.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
            throw LocalizedError("windows.errors.could_not_finish_creating_the_workspace_the_"
                                 "destination_may_already_ex");
    } catch (...) {
        std::error_code ignored;
        fs::remove_all(stage, ignored);
        throw;
    }
}

namespace {
class WorkspaceHash {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;

  public:
    WorkspaceHash() {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            throw LocalizedError("windows.errors.cannot_initialize_workspace_hash");
        if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
            throw LocalizedError("windows.errors.cannot_create_workspace_hash");
        }
    }

    ~WorkspaceHash() {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
    }

    void add(const void *data, size_t size) {
        if (size && BCryptHashData(hash, (PUCHAR)data, static_cast<ULONG>(size), 0) < 0)
            throw LocalizedError("windows.errors.cannot_hash_workspace_template");
    }

    std::array<unsigned char, 32> finish() {
        std::array<unsigned char, 32> result{};
        if (BCryptFinishHash(hash, result.data(), static_cast<ULONG>(result.size()), 0) < 0)
            throw LocalizedError("windows.errors.cannot_finish_workspace_hash");
        return result;
    }
};
} // namespace

std::string workspaceContentId(const fs::path &source) {
    std::vector<std::pair<fs::path, fs::path>> files;
    for (const auto &entry : {std::make_pair(source / L"profile", fs::path(L"profile")),
                              std::make_pair(sampleDirectory(source), fs::path(L"sample-data"))}) {
        const auto &dir = entry.first;
        if (reparse(dir) || !fs::is_directory(dir))
            throw LocalizedError("windows.errors.workspace_template_is_invalid");
        for (const auto &file : fs::recursive_directory_iterator(dir)) {
            if (reparse(file.path()))
                throw LocalizedError("windows.errors.workspace_template_contains_a_link");
            if (file.is_regular_file())
                files.emplace_back(entry.second / file.path().lexically_relative(dir), file.path());
            else if (!file.is_directory())
                throw LocalizedError("windows.errors.unsupported_workspace_template_item");
        }
    }
    std::sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
        return a.first.generic_u8string() < b.first.generic_u8string();
    });
    WorkspaceHash total;
    for (const auto &file : files) {
        const auto name = file.first.generic_u8string();
        total.add(name.data(), name.size());
        const char zero = 0;
        total.add(&zero, 1);
        std::ifstream input(file.second, std::ios::binary);
        if (!input)
            throw LocalizedError("windows.errors.cannot_read_workspace_template_file");
        WorkspaceHash part;
        std::array<char, 65536> buffer{};
        while (input.read(buffer.data(), buffer.size()) || input.gcount())
            part.add(buffer.data(), static_cast<size_t>(input.gcount()));
        if (input.bad())
            throw LocalizedError("windows.errors.cannot_read_workspace_template_file");
        const auto digest = part.finish();
        total.add(digest.data(), digest.size());
    }
    const auto digest = total.finish();
    std::ostringstream out;
    for (auto byte : digest)
        out << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(byte);
    return out.str();
}

WorkspaceTemplate::WorkspaceTemplate(const fs::path &source, const std::string &expectedContent) {
    if (expectedContent.empty()) {
        directory_ = source;
        return;
    }
    if (!source.is_absolute() || !fs::is_regular_file(source) || reparse(source) ||
        expectedContent.size() != 64 ||
        expectedContent.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw LocalizedError("windows.errors.the_packaged_workspace_template_is_invalid");
    wchar_t temp[MAX_PATH + 1]{};
    DWORD length = GetTempPathW(MAX_PATH, temp);
    if (!length || length >= MAX_PATH)
        throw LocalizedError(
            "windows.errors.cannot_locate_a_temporary_folder_for_the_workspace_template");
    for (unsigned i = 0; i < 100; ++i) {
        directory_ =
            fs::path(temp) / (L"retro-canvas-template-" + std::to_wstring(GetCurrentProcessId()) +
                              L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i));
        if (CreateDirectoryW(directory_.c_str(), nullptr)) {
            temporary_ = true;
            break;
        }
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            throw LocalizedError("windows.errors.cannot_create_a_temporary_workspace_template");
    }
    if (!temporary_)
        throw LocalizedError("windows.errors.cannot_create_a_temporary_workspace_template");
    try {
        wchar_t system[MAX_PATH + 1]{};
        length = GetSystemDirectoryW(system, MAX_PATH);
        if (!length || length >= MAX_PATH)
            throw LocalizedError("windows.errors.cannot_locate_the_windows_archive_tool");
        const auto tar = fs::path(system) / L"tar.exe";
        std::wstring command = L"\"" + tar.wstring() + L"\" -xf \"" + source.wstring() +
                               L"\" -C \"" + directory_.wstring() + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(tar.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                            nullptr, nullptr, &startup, &process))
            throw LocalizedError("windows.errors.cannot_start_the_windows_archive_tool");
        CloseHandle(process.hThread);
        const auto waited = WaitForSingleObject(process.hProcess, INFINITE);
        DWORD code = 1;
        const bool ok =
            waited == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &code) && code == 0;
        CloseHandle(process.hProcess);
        if (!ok || !validDesignerWorkspace(directory_) ||
            workspaceContentId(directory_) != expectedContent)
            throw LocalizedError(
                "windows.errors.the_packaged_workspace_template_could_not_be_verified");
    } catch (...) {
        std::error_code ignored;
        fs::remove_all(directory_, ignored);
        temporary_ = false;
        throw;
    }
}

WorkspaceTemplate::~WorkspaceTemplate() {
    if (temporary_) {
        std::error_code ignored;
        fs::remove_all(directory_, ignored);
    }
}

bool workspaceUpdateAvailable(const fs::path &source, const fs::path &workspace) {
    return workspaceUpdateAvailableForContent(workspaceContentId(source), workspace);
}

bool workspaceUpdateAvailableForContent(const std::string &id, const fs::path &workspace,
                                        bool ignoreDismissed) {
    if (!validDesignerWorkspace(workspace))
        throw LocalizedError("windows.errors.the_selected_workspace_is_invalid");
    if (!ignoreDismissed) {
        std::ifstream dismissed(workspace / L".retro-canvas-dismissed-update.json",
                                std::ios::binary);
        try {
            auto decision = nlohmann::json::parse(dismissed);
            if (decision.value("version", 0) == 1 && decision.value("content", "") == id)
                return false;
        } catch (...) { /* Missing or invalid decision must not hide an update. */
        }
    }
    std::ifstream input(workspace / L".retro-canvas-workspace.json", std::ios::binary);
    if (!input)
        return true;
    try {
        const auto marker = nlohmann::json::parse(input);
        return marker.value("type", "") != "retro-canvas-workspace" ||
               marker.value("version", 0) != 1 || marker.value("content", "") != id;
    } catch (...) {
        return true;
    }
}

void dismissWorkspaceUpdate(const std::string &id, const fs::path &workspace) {
    if (!validDesignerWorkspace(workspace) || id.size() != 64 ||
        id.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw LocalizedError("windows.errors.cannot_remember_the_workspace_update_decision");
    const auto destination = workspace / L".retro-canvas-dismissed-update.json";
    fs::path temporary;
    HANDLE file = INVALID_HANDLE_VALUE;
    for (unsigned i = 0; i < 100; ++i) {
        temporary = workspace /
                    (L".retro-canvas-dismissed-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                     std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(i) + L".tmp");
        file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (file != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_FILE_EXISTS)
            throw LocalizedError("windows.errors.cannot_save_the_workspace_update_decision");
    }
    if (file == INVALID_HANDLE_VALUE)
        throw LocalizedError("windows.errors.cannot_save_the_workspace_update_decision");
    const auto data = nlohmann::json{{"version", 1}, {"content", id}}.dump();
    DWORD written = 0;
    const bool ok =
        WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
        written == data.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok || !MoveFileExW(temporary.c_str(), destination.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str());
        throw LocalizedError("windows.errors.cannot_save_the_workspace_update_decision");
    }
}

namespace {
constexpr const wchar_t *journalName = L".retro-canvas-update.json";
constexpr const wchar_t *managedItems[] = {L"profile", L"workshop",
                                           L".retro-canvas-workspace.json"};
constexpr const wchar_t *updateItems[] = {L"profile", L"sample-data",
                                          L".retro-canvas-workspace.json"};

struct UpdateLock {
    HANDLE handle;

    explicit UpdateLock(const fs::path &workspace)
        : handle(CreateFileW((workspace / L".retro-canvas-update.lock").c_str(),
                             GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                             FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)) {
        if (handle == INVALID_HANDLE_VALUE)
            throw LocalizedError("windows.errors.another_workspace_update_is_running_or_the_update_"
                                 "lock_is_unavailable");
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(handle, &info) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
            CloseHandle(handle);
            handle = INVALID_HANDLE_VALUE;
            throw LocalizedError("windows.errors.invalid_workspace_update_lock");
        }
    }

    ~UpdateLock() {
        if (handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
    }
};

bool recoverUpdate(const fs::path &workspace) {
    const auto journalPath = workspace / journalName;
    if (!fs::exists(journalPath))
        return false;
    if (reparse(journalPath) || !fs::is_regular_file(journalPath))
        throw LocalizedError("windows.errors.invalid_workspace_recovery_journal");
    nlohmann::json journal;
    try {
        std::ifstream input(journalPath, std::ios::binary);
        journal = nlohmann::json::parse(input);
    } catch (...) {
        throw LocalizedError(
            "windows.errors.cannot_read_workspace_recovery_journal_previous_files_remain_in_retro");
    }
    if (journal.value("version", 0) != 1 || !journal.contains("old") ||
        !journal["old"].is_array() || journal["old"].size() != 3)
        throw LocalizedError("windows.errors.invalid_workspace_recovery_journal");
    for (const auto &item : journal["old"])
        if (!item.is_boolean())
            throw LocalizedError("windows.errors.invalid_workspace_recovery_journal");
    const auto backupName = fs::u8path(journal.at("backup").get<std::string>());
    const auto backupText = backupName.wstring();
    if (backupName != backupName.filename() || backupText.rfind(L".retro-canvas-update-", 0) != 0)
        throw LocalizedError("windows.errors.invalid_workspace_recovery_backup_name");
    const auto backupRoot = workspace / L".retro-canvas-backups";
    if (reparse(backupRoot) || !fs::is_directory(backupRoot))
        throw LocalizedError("windows.errors.invalid_workspace_backup_folder");
    const auto backup = backupRoot / backupName;
    if (reparse(backup) || !fs::is_directory(backup))
        throw LocalizedError("windows.errors.workspace_recovery_backup_is_unavailable");
    const auto displaced = backup / L"interrupted-new";
    if (fs::exists(displaced) && (reparse(displaced) || !fs::is_directory(displaced)))
        throw LocalizedError("windows.errors.invalid_workspace_recovery_folder");
    for (size_t i = 0; i < std::size(managedItems); ++i) {
        const bool hadOld = journal["old"][i].get<bool>();
        const auto name = managedItems[i];
        const auto target = workspace / name, saved = backup / name;
        if (fs::exists(saved)) {
            if (reparse(saved))
                throw LocalizedError(
                    "windows.errors.workspace_backup_contains_a_linked_managed_item");
            if (fs::exists(target)) {
                if (reparse(target))
                    throw LocalizedError("windows.errors.workspace_recovery_target_is_a_link");
                fs::create_directory(displaced);
                if (fs::exists(displaced / name))
                    throw LocalizedError("windows.errors.workspace_recovery_requires_manual_"
                                         "inspection_of_the_backup");
                fs::rename(target, displaced / name);
            }
            fs::rename(saved, target);
        } else if (hadOld && !fs::exists(target)) {
            throw LocalizedError("windows.errors.workspace_recovery_could_not_locate_an_original_"
                                 "item_in_the_backup");
        } else if (!hadOld && fs::exists(target)) {
            if (reparse(target))
                throw LocalizedError("windows.errors.workspace_recovery_target_is_a_link");
            fs::create_directory(displaced);
            if (fs::exists(displaced / name))
                throw LocalizedError(
                    "windows.errors.workspace_recovery_requires_manual_inspection_of_the_backup");
            fs::rename(target, displaced / name);
        }
    }
    if (!DeleteFileW(journalPath.c_str()))
        throw LocalizedError("windows.errors.could_not_finish_workspace_recovery");
    return true;
}
} // namespace

bool recoverDesignerWorkspace(const fs::path &workspace) {
    if (!workspace.is_absolute() || !fs::is_directory(workspace) || reparse(workspace))
        throw LocalizedError("windows.errors.workspace_must_be_a_regular_folder");
    if (!fs::exists(workspace / journalName))
        return false;
    UpdateLock lock(workspace);
    return recoverUpdate(workspace);
}

void updateDesignerWorkspace(const fs::path &source, const fs::path &workspace,
                             bool allowUnrecognized) {
    if (!workspace.is_absolute() || !fs::is_directory(workspace) || reparse(workspace) ||
        (!allowUnrecognized && !validDesignerWorkspace(workspace)))
        throw LocalizedError("windows.errors.workspace_must_be_a_regular_valid_folder");
    UpdateLock lock(workspace);
    if (recoverUpdate(workspace))
        throw LocalizedError("windows.errors.an_interrupted_workspace_update_was_restored_please_"
                             "try_updating_again");
    fs::path stage, backup;
    bool stageCreated = false, movedOld = false, movedNew = false;
    try {
        const auto backups = workspace / L".retro-canvas-backups";
        if (fs::exists(backups) && (reparse(backups) || !fs::is_directory(backups)))
            throw LocalizedError(
                "windows.errors.workspace_backup_location_is_not_a_regular_folder");
        stage = workspace.parent_path() /
                (L".retro-canvas-update-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                 std::to_wstring(GetTickCount64()));
        createDesignerWorkspace(source, stage);
        stageCreated = true;
        fs::create_directories(backups);
        backup = backups / stage.filename();
        if (!fs::create_directory(backup))
            throw LocalizedError("windows.errors.cannot_create_workspace_backup");
        const auto oldWorkshop = workspace / L"workshop";
        const auto legacySamples = oldWorkshop / L"sample-data";
        if (fs::exists(legacySamples)) {
            if (reparse(oldWorkshop) || reparse(legacySamples))
                throw LocalizedError("windows.errors.managed_workspace_item_is_a_link");
            fs::create_directory(backup / L"workshop");
            fs::rename(legacySamples, backup / L"workshop/sample-data");
            movedOld = true;
        }
        for (auto name : updateItems) {
            const auto target = workspace / name;
            if (fs::exists(target)) {
                if (reparse(target))
                    throw LocalizedError("windows.errors.managed_workspace_item_is_a_link");
                fs::rename(target, backup / name);
                movedOld = true;
            }
            fs::rename(stage / name, target);
            movedNew = true;
        }
    } catch (const std::exception &error) {
        if (stageCreated) {
            std::error_code ec;
            fs::remove_all(stage, ec);
        }
        throw WorkspaceUpdateError(error.what(), movedOld || movedNew,
                                   movedOld ? backup : fs::path{}, std::current_exception());
    }
    std::error_code ec;
    fs::remove_all(stage, ec);
}
