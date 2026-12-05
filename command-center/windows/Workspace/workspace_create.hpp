#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

class WorkspaceUpdateError : public std::runtime_error {
public:
    WorkspaceUpdateError(const std::string& detail, bool incomplete, std::filesystem::path backup)
        : std::runtime_error(detail), incomplete_(incomplete), backup_(std::move(backup)) {}
    bool incomplete() const { return incomplete_; }
    const std::filesystem::path& backup() const { return backup_; }
private:
    bool incomplete_;
    std::filesystem::path backup_;
};

class WorkspaceTemplate {
    std::filesystem::path directory_;
    bool temporary_ = false;
public:
    WorkspaceTemplate(const std::filesystem::path& source, const std::string& expectedContent = {});
    ~WorkspaceTemplate();
    WorkspaceTemplate(const WorkspaceTemplate&) = delete;
    WorkspaceTemplate& operator=(const WorkspaceTemplate&) = delete;
    const std::filesystem::path& path() const { return directory_; }
};

// Creates a new designer workspace; never replaces an existing destination.
void createDesignerWorkspace(const std::filesystem::path& source, const std::filesystem::path& destination);
bool validDesignerWorkspace(const std::filesystem::path& path);
std::string workspaceContentId(const std::filesystem::path& source);
bool workspaceUpdateAvailable(const std::filesystem::path& source, const std::filesystem::path& workspace);
bool workspaceUpdateAvailableForContent(const std::string& content, const std::filesystem::path& workspace);
void dismissWorkspaceUpdate(const std::string& content, const std::filesystem::path& workspace);
void updateDesignerWorkspace(const std::filesystem::path& source, const std::filesystem::path& workspace);
// Restores an interrupted update created by an older version. Returns true if recovered.
bool recoverDesignerWorkspace(const std::filesystem::path& workspace);
