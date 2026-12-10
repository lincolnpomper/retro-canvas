#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include "../localized_error.hpp"

class WorkspaceUpdateError : public std::runtime_error, public WrappedError {
  public:
    WorkspaceUpdateError(const std::string &detail, bool incomplete, std::filesystem::path backup,
                         std::exception_ptr cause = {})
        : std::runtime_error(detail), incomplete_(incomplete), backup_(std::move(backup)),
          cause_(std::move(cause)) {}

    bool incomplete() const {
        return incomplete_;
    }

    const std::filesystem::path &backup() const {
        return backup_;
    }

    std::exception_ptr cause() const override {
        return cause_;
    }

  private:
    bool incomplete_;
    std::filesystem::path backup_;
    std::exception_ptr cause_;
};

class WorkspaceTemplate {
    std::filesystem::path directory_;
    bool temporary_ = false;

  public:
    WorkspaceTemplate(const std::filesystem::path &source, const std::string &expectedContent = {});
    ~WorkspaceTemplate();
    WorkspaceTemplate(const WorkspaceTemplate &) = delete;
    WorkspaceTemplate &operator=(const WorkspaceTemplate &) = delete;

    const std::filesystem::path &path() const {
        return directory_;
    }
};

// Creates a new designer workspace; never replaces an existing destination.
void createDesignerWorkspace(const std::filesystem::path &source,
                             const std::filesystem::path &destination);
bool validDesignerWorkspace(const std::filesystem::path &path);
std::string workspaceContentId(const std::filesystem::path &source);
bool workspaceUpdateAvailable(const std::filesystem::path &source,
                              const std::filesystem::path &workspace);
bool workspaceUpdateAvailableForContent(const std::string &content,
                                        const std::filesystem::path &workspace,
                                        bool ignoreDismissed = false);
void dismissWorkspaceUpdate(const std::string &content, const std::filesystem::path &workspace);
void updateDesignerWorkspace(const std::filesystem::path &source,
                             const std::filesystem::path &workspace,
                             bool allowUnrecognized = false);
// Restores an interrupted update created by an older version. Returns true if recovered.
bool recoverDesignerWorkspace(const std::filesystem::path &workspace);
