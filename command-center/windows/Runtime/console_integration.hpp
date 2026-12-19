#pragma once
#include <filesystem>
#include <string>

struct ConsoleIntegrationTools {
    std::filesystem::path cli;
    std::filesystem::path workspace;
    std::filesystem::path renderer;
    std::filesystem::path script;
    std::filesystem::path stockLauncher;
    std::filesystem::path stockManager;
    std::wstring (*quoteArg)(const std::wstring &);
};

struct ConsoleIntegrationResult {
    unsigned long exitCode;
    std::string output;
};

ConsoleIntegrationResult runConsoleIntegration(const ConsoleIntegrationTools &tools,
                                               const std::wstring &host,
                                               const std::wstring &action);
