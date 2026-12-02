#pragma once
#include <filesystem>

// Creates a new designer workspace; never replaces an existing destination.
void createDesignerWorkspace(const std::filesystem::path& source, const std::filesystem::path& destination);
bool validDesignerWorkspace(const std::filesystem::path& path);
