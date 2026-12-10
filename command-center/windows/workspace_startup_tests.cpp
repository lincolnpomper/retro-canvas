#include "workspace_startup.hpp"
#include "app_settings.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;

int main() {
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    auto root =
        fs::path(temp) / (L"retro-first-workspace-test-" + std::to_wstring(GetCurrentProcessId()) +
                          L"-" + std::to_wstring(GetTickCount64()));
    try {
        if (!windowsLocalAppDataFolder().is_absolute())
            throw std::runtime_error("Windows local app data path is unavailable.");
        auto source = root / L"template", localData = root / L"local application data",
             settings = root / L"config/settings.json";
        fs::create_directories(source / L"profile");
        fs::create_directories(source / L"workshop/sample-data");
        fs::create_directories(localData);
        {
            std::ofstream(source / L"profile/index.json") << R"({"profiles":{}})";
        }
        auto workspace = initializeFirstWorkspace(source, localData, settings, root);
        auto values = readAppSettings(settings, root);
        if (workspace != localData / L"Retro-Canvas" ||
            fs::u8path(values.at("workspace").get<std::string>()) != workspace ||
            fs::u8path(values.at("test_sessions").get<std::string>()) != workspace / L"testing" ||
            fs::u8path(values.at("screenshots").get<std::string>()) != workspace / L"screenshots" ||
            !fs::is_directory(workspace / L"screenshots"))
            throw std::runtime_error("First workspace or local paths are incorrect.");
        {
            std::ofstream(workspace / L"profile/custom.txt") << "keep";
        }
        bool rejected = false;
        try {
            initializeFirstWorkspace(source, localData, settings, root);
        } catch (...) {
            rejected = true;
        }
        if (!rejected || readAppSettings(settings, root) != values ||
            !fs::exists(workspace / L"profile/custom.txt"))
            throw std::runtime_error("Existing settings or workspace were changed.");
        auto secondSettings = root / L"second/settings.json";
        if (initializeFirstWorkspace(source, localData, secondSettings, root) != workspace ||
            !fs::exists(workspace / L"profile/custom.txt"))
            throw std::runtime_error("Existing valid workspace was not preserved.");
        auto otherLocalData = root / L"other local data";
        fs::create_directories(otherLocalData / L"Retro-Canvas");
        {
            std::ofstream(otherLocalData / L"Retro-Canvas/keep.txt") << "keep";
        }
        auto thirdSettings = root / L"third/settings.json";
        rejected = false;
        try {
            initializeFirstWorkspace(source, otherLocalData, thirdSettings, root);
        } catch (...) {
            rejected = true;
        }
        if (!rejected || fs::exists(thirdSettings) ||
            !fs::exists(otherLocalData / L"Retro-Canvas/keep.txt"))
            throw std::runtime_error("Existing unrelated folder was not preserved.");
        if (emptyWorkspace(otherLocalData / L"Retro-Canvas"))
            throw std::runtime_error("A nonempty folder was considered safe to recreate.");
        auto emptyLocalData = root / L"empty local data";
        auto emptyWorkspace = emptyLocalData / L"Retro-Canvas";
        fs::create_directories(emptyWorkspace);
        if (!::emptyWorkspace(emptyWorkspace))
            throw std::runtime_error("Empty default workspace was not recognized.");
        createEmptyWorkspace(source, emptyWorkspace);
        if (!fs::exists(emptyWorkspace / L"profile/index.json"))
            throw std::runtime_error("Empty default workspace was not created.");
        auto missingLocalData = root / L"missing local data";
        fs::create_directories(missingLocalData);
        auto missingWorkspace = missingLocalData / L"Retro-Canvas";
        if (!::emptyWorkspace(missingWorkspace))
            throw std::runtime_error("Missing default workspace was not recognized.");
        createEmptyWorkspace(source, missingWorkspace);
        if (!fs::exists(missingWorkspace / L"profile/index.json"))
            throw std::runtime_error("Missing default workspace was not created.");
        auto failedLocalData = root / L"failed settings local data";
        fs::create_directories(failedLocalData);
        {
            std::ofstream(root / L"not-a-directory") << "keep";
        }
        rejected = false;
        try {
            initializeFirstWorkspace(source, failedLocalData,
                                     root / L"not-a-directory/settings.json", root);
        } catch (...) {
            rejected = true;
        }
        auto created = failedLocalData / L"Retro-Canvas";
        if (!rejected || !fs::exists(created / L"profile/index.json"))
            throw std::runtime_error("Workspace was lost when saving settings failed.");
        if (initializeFirstWorkspace(source, failedLocalData, root / L"recovered/settings.json",
                                     root) != created)
            throw std::runtime_error("Could not recover the workspace after a settings failure.");
        fs::remove_all(root);
        std::cout << "PASS: first workspace setup\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        std::error_code ignored;
        fs::remove_all(root, ignored);
        return 1;
    }
}
