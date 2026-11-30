#include "workspace_create.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace fs = std::filesystem;
int main() {
    wchar_t temp[MAX_PATH]{}; GetTempPathW(MAX_PATH, temp);
    auto root = fs::path(temp) / (L"retro-workspace-create-test-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    try {
        const auto source = root / L"source", destination = root / L"new workspace";
        fs::create_directories(source / L"profile/game");
        fs::create_directories(source / L"workshop/sample-data");
        { std::ofstream(source / L"profile/index.json") << "index"; std::ofstream(source / L"profile/game/layout.json") << "layout";
          std::ofstream(source / L"workshop/sample-data/game.json") << "data"; }
        createDesignerWorkspace(source, destination);
        if (!fs::is_regular_file(destination / L"profile/game/layout.json") || !fs::is_regular_file(destination / L"workshop/sample-data/game.json"))
            throw std::runtime_error("Workspace resources were not copied.");
        { std::ofstream(destination / L"profile/game/layout.json") << "custom"; }
        bool rejected = false;
        try { createDesignerWorkspace(source, destination); } catch (...) { rejected = true; }
        std::ifstream in(destination / L"profile/game/layout.json"); std::string value; in >> value; in.close();
        if (!rejected || value != "custom") throw std::runtime_error("Existing workspace was not preserved.");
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
