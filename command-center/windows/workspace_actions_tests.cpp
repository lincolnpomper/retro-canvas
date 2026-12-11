#define NOMINMAX
#include <windows.h>
#include "workspace_actions.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

int main() {
    wchar_t temporary[MAX_PATH]{};
    if (!GetTempPathW(MAX_PATH, temporary))
        return 1;
    const auto root = fs::path(temporary) /
                      (L"retro-workspace-actions-test-" + std::to_wstring(GetCurrentProcessId()) +
                       L"-" + std::to_wstring(GetTickCount64()));
    try {
        const auto workspace = root / L"workspace";
        fs::create_directories(workspace / L"profile");
        std::ofstream(workspace / L"profile/index.json") << R"({"profiles":{}})";
        bool running = false;
        WorkspaceActions actions{
            root,
            false,
            [&] { return running; },
            [&] { return running; },
            [&] { return root / L"logs"; },
            [](const char *, const wchar_t *fallback) { return std::wstring(fallback); },
            [](const RuntimeIssue &) { return std::wstring(); }};
        auto expectFailure = [&](const fs::path &target, const fs::path &current,
                                 const char *expected) {
            try {
                actions.prepareForSettings(target, current);
            } catch (const std::runtime_error &error) {
                if (std::string(error.what()) == expected)
                    return;
                throw;
            }
            throw std::runtime_error("Expected workspace preparation to fail.");
        };
        expectFailure(L"relative", workspace, "Workspace must be an absolute path.");
        running = true;
        expectFailure(workspace, root / L"other",
                      "Close the Workshop and game test before changing workspace.");
        std::ofstream(workspace / L".retro-canvas-update.json") << "{}";
        expectFailure(workspace, workspace,
                      "Close Workshop and game tests before recovering the workspace.");
        fs::remove(workspace / L".retro-canvas-update.json");
        actions.prepareForSettings(workspace, workspace);
        running = false;
        actions.prepareForSettings(workspace, workspace);
        const auto invalid = root / L"invalid";
        fs::create_directory(invalid);
        expectFailure(invalid, workspace,
                      "The selected folder is not a workspace. Choose an existing workspace or a "
                      "new folder path.");
        if (!fs::is_directory(invalid) || !validDesignerWorkspace(workspace))
            throw std::runtime_error("Workspace preparation changed existing files.");
        const auto initial = actions.initialize(
            workspace, [&] { return root / L"missing-settings.json"; }, [&] { return root; });
        if (initial.root != workspace || !initial.warning.empty())
            throw std::runtime_error("Development workspace did not survive initialization.");
        const auto failed = actions.initialize(
            workspace, []() -> fs::path { throw std::runtime_error("settings unavailable"); },
            [&] { return root; });
        if (failed.root != workspace ||
            failed.warning != L"windows.workspace.settings_unreadable_dev")
            throw std::runtime_error(
                "Settings failure did not preserve the development workspace warning.");
        fs::remove_all(root);
        std::cout << "PASS: workspace settings preparation\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
