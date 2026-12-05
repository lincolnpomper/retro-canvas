#pragma once
#include "../localization.hpp"
#include <filesystem>
#include <functional>

struct ConsoleCaptureResult {
    std::filesystem::path folder;
    std::wstring message;
};

ConsoleCaptureResult captureConsoleScreens(const std::filesystem::path& cli,
    const std::filesystem::path& workspace, std::wstring (*quoteArg)(const std::wstring&),
    const LocalizedText& text, const std::function<std::wstring(const std::string&)>& wide);
