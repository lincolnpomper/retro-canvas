#pragma once
#include <filesystem>

std::filesystem::path windowsLocalAppDataFolder();
bool emptyWorkspace(const std::filesystem::path &workspace);
void createEmptyWorkspace(const std::filesystem::path &source,
                          const std::filesystem::path &workspace);
// Called only when the installed app has no settings file.
std::filesystem::path initializeFirstWorkspace(const std::filesystem::path &source,
                                               const std::filesystem::path &localAppData,
                                               const std::filesystem::path &settingsFile,
                                               const std::filesystem::path &home);
