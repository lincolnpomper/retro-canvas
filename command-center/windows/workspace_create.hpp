#pragma once
#include <filesystem>
#include <string>

// Creates a new designer workspace; never replaces an existing destination.
void createDesignerWorkspace(const std::filesystem::path& source, const std::filesystem::path& destination);
bool validDesignerWorkspace(const std::filesystem::path& path);
std::string workspaceContentId(const std::filesystem::path& source);
bool workspaceUpdateAvailable(const std::filesystem::path& source, const std::filesystem::path& workspace);
bool workspaceUpdateAvailableForContent(const std::string& content, const std::filesystem::path& workspace);
void updateDesignerWorkspace(const std::filesystem::path& source, const std::filesystem::path& workspace);
// Restores an interrupted update before the workspace is opened. Returns true if recovered.
bool recoverDesignerWorkspace(const std::filesystem::path& workspace);
