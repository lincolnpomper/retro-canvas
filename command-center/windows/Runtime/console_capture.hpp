#pragma once
#include "../localization.hpp"
#include <filesystem>
#include <functional>

struct ConsoleCaptureResult {
    std::filesystem::path folder;
    std::wstring message;
    std::filesystem::path top, bottom;
};

ConsoleCaptureResult
captureConsoleScreens(const std::filesystem::path &cli, const std::filesystem::path &workspace,
                      std::wstring (*quoteArg)(const std::wstring &), const LocalizedText &text,
                      const std::function<std::wstring(const std::string &)> &wide,
                      const std::wstring &host = {});
ConsoleCaptureResult
captureLocalScreens(const std::filesystem::path &cli, const std::filesystem::path &workspace,
                    const std::filesystem::path &session,
                    std::wstring (*quoteArg)(const std::wstring &), const LocalizedText &text,
                    const std::function<std::wstring(const std::string &)> &wide);
