#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace companion {
inline std::vector<std::string> windows_utf8_arguments() {
    int count = 0;
    auto **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments)
        throw std::runtime_error("Cannot read Windows command line.");

    struct Cleanup {
        wchar_t **value;

        ~Cleanup() {
            LocalFree(value);
        }
    } cleanup{arguments};

    std::vector<std::string> result;
    for (int i = 1; i < count; ++i) {
        const auto size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, arguments[i], -1,
                                              nullptr, 0, nullptr, nullptr);
        if (!size)
            throw std::runtime_error("Invalid Windows command line.");
        std::string value(static_cast<size_t>(size), '\0');
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, arguments[i], -1, value.data(),
                                 size, nullptr, nullptr))
            throw std::runtime_error("Cannot convert Windows command line.");
        value.pop_back();
        result.push_back(std::move(value));
    }
    return result;
}
} // namespace companion
#endif
