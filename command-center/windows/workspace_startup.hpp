#pragma once
#include <filesystem>

std::filesystem::path windowsLocalAppDataFolder();
// Called only when the installed app has no settings file.
std::filesystem::path initializeFirstWorkspace(const std::filesystem::path& source,
    const std::filesystem::path& localAppData, const std::filesystem::path& settingsFile,
    const std::filesystem::path& home);
