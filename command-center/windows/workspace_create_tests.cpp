#include "workspace_create.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>
namespace fs = std::filesystem;
int main() {
    wchar_t temp[MAX_PATH]{}; GetTempPathW(MAX_PATH, temp);
    auto root = fs::path(temp) / (L"retro-workspace-create-test-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    try {
        const auto source = root / L"source", destination = root / L"new workspace";
        fs::create_directories(source / L"profile/game");
        fs::create_directories(source / L"workshop/sample-data");
        { std::ofstream(source / L"profile/index.json") << R"({"profiles":{}})"; std::ofstream(source / L"profile/game/layout.json") << "layout";
          std::ofstream(source / L"workshop/sample-data/game.json") << "data"; }
        createDesignerWorkspace(source, destination);
        if (workspaceUpdateAvailable(source, destination)) throw std::runtime_error("New workspace was not marked current.");
        const auto originalId = workspaceContentId(source);
        if (workspaceUpdateAvailableForContent(originalId, destination) || !workspaceUpdateAvailableForContent(std::string(64, '0'), destination))
            throw std::runtime_error("Packaged workspace identifier was not compared correctly.");
        if (!fs::is_regular_file(destination / L"profile/game/layout.json") || !fs::is_regular_file(destination / L"workshop/sample-data/game.json"))
            throw std::runtime_error("Workspace resources were not copied.");
        { std::ofstream(destination / L"profile/game/layout.json") << "custom"; }
        bool rejected = false;
        try { createDesignerWorkspace(source, destination); } catch (...) { rejected = true; }
        std::ifstream in(destination / L"profile/game/layout.json"); std::string value; in >> value; in.close();
        if (!rejected || value != "custom") throw std::runtime_error("Existing workspace was not preserved.");
        std::ofstream(destination / L"layout-projects/keep.txt") << "project";
        std::ofstream(source / L"profile/game/layout.json") << "new layout";
        if (!workspaceUpdateAvailable(source, destination)) throw std::runtime_error("Template update was not detected.");
        updateDesignerWorkspace(source, destination);
        if (workspaceUpdateAvailable(source, destination) || !fs::exists(destination / L"layout-projects/keep.txt"))
            throw std::runtime_error("Update did not preserve user files or marker.");
        bool foundBackup = false;
        for (const auto& entry : fs::directory_iterator(destination / L".retro-canvas-backups")) {
            std::ifstream old(entry.path() / L"profile/game/layout.json"); std::string previous; old >> previous;
            foundBackup |= previous == "custom";
        }
        if (!foundBackup) throw std::runtime_error("Update did not back up the previous layout.");
        fs::remove(destination / L".retro-canvas-workspace.json");
        if (!workspaceUpdateAvailable(source, destination)) throw std::runtime_error("Unmarked workspace was not offered an update.");
        HANDLE locked = CreateFileW((destination / L"workshop").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (locked == INVALID_HANDLE_VALUE) throw std::runtime_error("Could not lock test directory.");
        rejected = false;
        try { updateDesignerWorkspace(source, destination); } catch (...) { rejected = true; }
        CloseHandle(locked);
        if (!rejected || !fs::exists(destination / L"profile/game/layout.json") || !fs::exists(destination / L"workshop/sample-data/game.json"))
            throw std::runtime_error("Failed update did not restore managed folders.");
        // Simulate termination after the old profile was moved and a new one installed.
        const auto interrupted = destination / L".retro-canvas-backups/.retro-canvas-update-test";
        fs::create_directories(interrupted);
        fs::rename(destination / L"profile", interrupted / L"profile");
        fs::create_directories(destination / L"profile/game");
        std::ofstream(destination / L"profile/game/layout.json") << "incomplete update";
        std::ofstream(destination / L".retro-canvas-update.json") << nlohmann::json{{"version",1},{"backup",".retro-canvas-update-test"},{"old",{true,true,false}}};
        if (!recoverDesignerWorkspace(destination) || !validDesignerWorkspace(destination) ||
            fs::exists(destination / L".retro-canvas-update.json") ||
            !fs::exists(interrupted / L"interrupted-new/profile/game/layout.json") ||
            !fs::exists(destination / L"layout-projects/keep.txt"))
            throw std::runtime_error("Interrupted workspace update was not recovered safely.");
        if (recoverDesignerWorkspace(destination)) throw std::runtime_error("Recovery was not idempotent.");
        std::ofstream(destination / L".retro-canvas-update.json") << nlohmann::json{{"version",1},{"backup","../outside"},{"old",{true,true,false}}};
        rejected = false;
        try { recoverDesignerWorkspace(destination); } catch (...) { rejected = true; }
        if (!rejected || !validDesignerWorkspace(destination) || !fs::exists(interrupted / L"interrupted-new/profile/game/layout.json"))
            throw std::runtime_error("Invalid recovery journal was not rejected safely.");
        fs::remove(destination / L".retro-canvas-update.json");
        rejected = false; try { createDesignerWorkspace(source, source / L"nested"); } catch (...) { rejected = true; }
        if (!rejected || fs::exists(source / L"nested")) throw std::runtime_error("Nested destination was not rejected.");
        rejected = false; try { createDesignerWorkspace(root / L"missing", root / L"other"); } catch (...) { rejected = true; }
        if (!rejected || fs::exists(root / L"other")) throw std::runtime_error("Invalid source was not rejected.");
        // Developer mode or administrator privileges may be required for symlinks.
        const auto link = source / L"profile/game/link.json";
        if (CreateSymbolicLinkW(link.c_str(), (source / L"profile/game/layout.json").c_str(), 2)) {
            rejected = false; try { createDesignerWorkspace(source, root / L"linked source"); } catch (...) { rejected = true; }
            if (!rejected || fs::exists(root / L"linked source")) throw std::runtime_error("Linked source was not rejected.");
        }
        for (const auto& item : fs::directory_iterator(root))
            if (item.path().filename().wstring().find(L".retro-canvas-stage-") == 0) throw std::runtime_error("Staging folder was left behind.");
        fs::remove_all(root); std::cout << "PASS: safe workspace creation\n"; return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n'; std::error_code ignored; fs::remove_all(root, ignored); return 1;
    }
}
