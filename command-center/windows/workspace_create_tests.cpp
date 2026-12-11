#include "workspace_create.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>
namespace fs = std::filesystem;

int main() {
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    auto root =
        fs::path(temp) / (L"retro-workspace-create-test-" + std::to_wstring(GetCurrentProcessId()) +
                          L"-" + std::to_wstring(GetTickCount64()));
    try {
        const auto source = root / L"source", destination = root / L"new workspace";
        fs::create_directories(source / L"profile/game");
        fs::create_directories(source / L"workshop/sample-data");
        {
            std::ofstream(source / L"profile/index.json") << R"({"profiles":{}})";
            std::ofstream(source / L"profile/game/layout.json") << "layout";
            std::ofstream(source / L"workshop/sample-data/game.json") << "data";
        }
        createDesignerWorkspace(source, destination);
        if (workspaceUpdateAvailable(source, destination))
            throw std::runtime_error("New workspace was not marked current.");
        const auto originalId = workspaceContentId(source);
        const auto archive = root / L"workspace-template.zip";
        wchar_t system[MAX_PATH]{};
        GetSystemDirectoryW(system, MAX_PATH);
        const auto tar = fs::path(system) / L"tar.exe";
        auto command =
            L"\"" + tar.wstring() + L"\" -a -cf \"" + archive.wstring() + L"\" profile workshop";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(tar.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                            nullptr, source.c_str(), &startup, &process))
            throw std::runtime_error("Could not create template archive fixture.");
        CloseHandle(process.hThread);
        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD archiveCode = 1;
        GetExitCodeProcess(process.hProcess, &archiveCode);
        CloseHandle(process.hProcess);
        if (archiveCode != 0)
            throw std::runtime_error("Could not create template archive fixture.");
        fs::path extracted;
        {
            WorkspaceTemplate zipped(archive, originalId);
            extracted = zipped.path();
            if (!validDesignerWorkspace(extracted) || workspaceContentId(extracted) != originalId)
                throw std::runtime_error("Zipped template was not extracted correctly.");
            createDesignerWorkspace(extracted, root / L"zipped workspace");
        }
        if (fs::exists(extracted) || workspaceUpdateAvailable(source, root / L"zipped workspace"))
            throw std::runtime_error("Extracted template was not cleaned up or workspace differs.");
        bool badArchiveRejected = false;
        try {
            WorkspaceTemplate zipped(archive, std::string(64, '0'));
        } catch (...) {
            badArchiveRejected = true;
        }
        if (!badArchiveRejected)
            throw std::runtime_error("Template with incorrect content id was accepted.");
        if (workspaceUpdateAvailableForContent(originalId, destination) ||
            !workspaceUpdateAvailableForContent(std::string(64, '0'), destination))
            throw std::runtime_error("Packaged workspace identifier was not compared correctly.");
        if (!fs::is_regular_file(destination / L"profile/game/layout.json") ||
            !fs::is_regular_file(destination / L"sample-data/game.json") ||
            fs::exists(destination / L"workshop"))
            throw std::runtime_error("Workspace resources were not copied.");
        {
            std::ofstream(destination / L"profile/game/layout.json") << "custom";
        }
        if (workspaceUpdateAvailable(source, destination))
            throw std::runtime_error("A user layout edit was treated as a template update.");
        bool rejected = false;
        try {
            createDesignerWorkspace(source, destination);
        } catch (...) {
            rejected = true;
        }
        std::ifstream in(destination / L"profile/game/layout.json");
        std::string value;
        in >> value;
        in.close();
        if (!rejected || value != "custom")
            throw std::runtime_error("Existing workspace was not preserved.");
        std::ofstream(destination / L"keep.txt") << "unrelated";
        std::ofstream(destination / L"sample-data/game.json") << "custom sample";
        fs::create_directories(destination / L"workshop/sample-data");
        std::ofstream(destination / L"workshop/sample-data/legacy.json") << "legacy sample";
        std::ofstream(destination / L"workshop/keep.txt") << "unrelated";
        std::ofstream(source / L"profile/game/layout.json") << "new layout";
        if (!workspaceUpdateAvailable(source, destination))
            throw std::runtime_error("Template update was not detected.");
        const auto declinedId = workspaceContentId(source);
        dismissWorkspaceUpdate(declinedId, destination);
        if (workspaceUpdateAvailable(source, destination))
            throw std::runtime_error("Declined update was offered again.");
        if (!workspaceUpdateAvailableForContent(declinedId, destination, true))
            throw std::runtime_error("Manual update did not find the dismissed update.");
        if (workspaceUpdateAvailableForContent(originalId, destination, true))
            throw std::runtime_error("Manual update treated the current workspace as outdated.");
        std::ofstream(source / L"profile/game/layout.json") << "newer layout";
        if (!workspaceUpdateAvailable(source, destination))
            throw std::runtime_error("A new template was hidden by an older decision.");
        updateDesignerWorkspace(source, destination);
        if (workspaceUpdateAvailable(source, destination) || !fs::exists(destination / L"keep.txt"))
            throw std::runtime_error("Update did not preserve user files or marker.");
        bool foundBackup = false, foundSampleBackup = false, foundLegacyBackup = false;
        for (const auto &entry : fs::directory_iterator(destination / L".retro-canvas-backups")) {
            std::ifstream old(entry.path() / L"profile/game/layout.json");
            std::string previous;
            old >> previous;
            foundBackup |= previous == "custom";
            std::ifstream sample(entry.path() / L"sample-data/game.json");
            std::string sampleValue;
            std::getline(sample, sampleValue);
            foundSampleBackup |= sampleValue == "custom sample";
            std::ifstream legacy(entry.path() / L"workshop/sample-data/legacy.json");
            std::string legacyValue;
            std::getline(legacy, legacyValue);
            foundLegacyBackup |= legacyValue == "legacy sample";
        }
        if (!foundBackup || !foundSampleBackup || !foundLegacyBackup ||
            !fs::exists(destination / L"workshop/keep.txt") ||
            fs::exists(destination / L"workshop/sample-data"))
            throw std::runtime_error("Update did not back up the previous layout and samples or "
                                     "preserve unrelated files.");
        const auto unrecognized = root / L"unrecognized workspace";
        fs::create_directories(unrecognized / L"profile");
        std::ofstream(unrecognized / L"profile/custom.txt") << "old profile";
        std::ofstream(unrecognized / L"keep.txt") << "unrelated";
        rejected = false;
        try {
            updateDesignerWorkspace(source, unrecognized);
        } catch (...) {
            rejected = true;
        }
        if (!rejected || !fs::exists(unrecognized / L"profile/custom.txt"))
            throw std::runtime_error("Unrecognized folder was changed without approval.");
        updateDesignerWorkspace(source, unrecognized, true);
        bool foundUnrecognizedBackup = false;
        for (const auto &entry : fs::directory_iterator(unrecognized / L".retro-canvas-backups"))
            foundUnrecognizedBackup |= fs::exists(entry.path() / L"profile/custom.txt");
        if (!validDesignerWorkspace(unrecognized) || !foundUnrecognizedBackup ||
            !fs::exists(unrecognized / L"keep.txt"))
            throw std::runtime_error("Approved unrecognized workspace did not preserve its files.");
        fs::remove(destination / L".retro-canvas-workspace.json");
        if (!workspaceUpdateAvailable(source, destination))
            throw std::runtime_error("Unmarked workspace was not offered an update.");
        std::ofstream(destination / L"profile/game/layout.json") << "before failure";
        HANDLE locked = CreateFileW((destination / L"sample-data").c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (locked == INVALID_HANDLE_VALUE)
            throw std::runtime_error("Could not lock test directory.");
        rejected = false;
        fs::path failedBackup;
        try {
            updateDesignerWorkspace(source, destination);
        } catch (const WorkspaceUpdateError &error) {
            rejected = error.incomplete();
            failedBackup = error.backup();
        }
        CloseHandle(locked);
        std::ifstream previousProfile(failedBackup / L"profile/game/layout.json");
        std::string previous;
        std::getline(previousProfile, previous);
        std::ifstream newProfile(destination / L"profile/game/layout.json");
        std::string updated;
        std::getline(newProfile, updated);
        previousProfile.close();
        newProfile.close();
        if (!rejected || failedBackup.empty() || previous != "before failure" ||
            updated != "newer layout" || !fs::exists(destination / L"sample-data/game.json") ||
            fs::exists(destination / L".retro-canvas-update.json"))
            throw std::runtime_error(
                "Failed update did not preserve its backup and partial changes.");
        rejected = false;
        try {
            updateDesignerWorkspace(root / L"missing", destination);
        } catch (const WorkspaceUpdateError &error) {
            rejected = !error.incomplete() && error.backup().empty();
        }
        if (!rejected)
            throw std::runtime_error("An early failure was reported as a partial update.");
        // Simulate an interrupted update created by an older application version.
        const auto interrupted = destination / L".retro-canvas-backups/.retro-canvas-update-test";
        fs::create_directories(interrupted);
        fs::rename(destination / L"profile", interrupted / L"profile");
        fs::create_directories(destination / L"profile/game");
        std::ofstream(destination / L"profile/game/layout.json") << "incomplete update";
        std::ofstream(destination / L".retro-canvas-update.json") << nlohmann::json{
            {"version", 1}, {"backup", ".retro-canvas-update-test"}, {"old", {true, true, false}}};
        if (!recoverDesignerWorkspace(destination) || !validDesignerWorkspace(destination) ||
            fs::exists(destination / L".retro-canvas-update.json") ||
            !fs::exists(interrupted / L"interrupted-new/profile/game/layout.json") ||
            !fs::exists(destination / L"keep.txt"))
            throw std::runtime_error("Interrupted workspace update was not recovered safely.");
        if (recoverDesignerWorkspace(destination))
            throw std::runtime_error("Recovery was not idempotent.");
        std::ofstream(destination / L".retro-canvas-update.json") << nlohmann::json{
            {"version", 1}, {"backup", "../outside"}, {"old", {true, true, false}}};
        rejected = false;
        try {
            recoverDesignerWorkspace(destination);
        } catch (...) {
            rejected = true;
        }
        if (!rejected || !validDesignerWorkspace(destination) ||
            !fs::exists(interrupted / L"interrupted-new/profile/game/layout.json"))
            throw std::runtime_error("Invalid recovery journal was not rejected safely.");
        fs::remove(destination / L".retro-canvas-update.json");
        rejected = false;
        try {
            createDesignerWorkspace(source, source / L"nested");
        } catch (...) {
            rejected = true;
        }
        if (!rejected || fs::exists(source / L"nested"))
            throw std::runtime_error("Nested destination was not rejected.");
        rejected = false;
        try {
            createDesignerWorkspace(root / L"missing", root / L"other");
        } catch (...) {
            rejected = true;
        }
        if (!rejected || fs::exists(root / L"other"))
            throw std::runtime_error("Invalid source was not rejected.");
        // Developer mode or administrator privileges may be required for symlinks.
        const auto link = source / L"profile/game/link.json";
        if (CreateSymbolicLinkW(link.c_str(), (source / L"profile/game/layout.json").c_str(), 2)) {
            rejected = false;
            try {
                createDesignerWorkspace(source, root / L"linked source");
            } catch (...) {
                rejected = true;
            }
            if (!rejected || fs::exists(root / L"linked source"))
                throw std::runtime_error("Linked source was not rejected.");
        }
        for (const auto &item : fs::directory_iterator(root))
            if (item.path().filename().wstring().find(L".retro-canvas-stage-") == 0)
                throw std::runtime_error("Staging folder was left behind.");
        fs::remove_all(root);
        std::cout << "PASS: safe workspace creation\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        std::error_code ignored;
        fs::remove_all(root, ignored);
        return 1;
    }
}
