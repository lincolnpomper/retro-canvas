#pragma once
#include "workspace_create.hpp"
#include "../runtime_diagnostics.hpp"
#include <filesystem>
#include <functional>
#include <string>

struct WorkspaceStartupState {
    std::filesystem::path root;
    std::wstring warning;
};

struct WorkspaceActions {
    std::filesystem::path toolRoot;
    bool packaged;
    std::function<bool()> toolsRunning;
    std::function<bool()> toolsBusy;
    std::function<std::filesystem::path()> logDirectory;
    std::function<std::wstring(const char *, const wchar_t *)> text;
    std::function<std::wstring(const RuntimeIssue &)> format;

    static std::filesystem::path findDevelopmentWorkspace();
    WorkspaceTemplate workspaceTemplate() const;
    void reportFailure(const std::filesystem::path &workspace, const std::exception &error) const;
    void offerUpdate(const std::filesystem::path &workspace) const;
    bool updateManually(const std::filesystem::path &workspace) const;
    void prepareForSettings(const std::filesystem::path &workspace,
                            const std::filesystem::path &current) const;
    WorkspaceStartupState initialize(std::filesystem::path initialRoot,
                                     const std::function<std::filesystem::path()> &settingsFile,
                                     const std::function<std::filesystem::path()> &home) const;

  private:
    std::wstring errorDetail(const char *detail) const;
    std::wstring displayException(const std::exception &error) const;
    std::string packagedContentId() const;
    [[noreturn]] void fail(const std::filesystem::path &workspace,
                           const std::exception &error) const;
};
