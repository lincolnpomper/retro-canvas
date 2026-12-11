#define NOMINMAX
#include <windows.h>
#include "workshop_save.hpp"
#include <algorithm>
#include <atomic>
#include <system_error>

namespace retro_canvas::windows::workshop {
namespace fs = std::filesystem;

namespace {
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;

    ~Handle() {
        if (value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }
};

struct Temporary {
    fs::path file;

    ~Temporary() {
        if (!file.empty())
            DeleteFileW(file.c_str());
    }
};

std::string read(HANDLE file) {
    LARGE_INTEGER start{};
    if (!SetFilePointerEx(file, start, nullptr, FILE_BEGIN))
        throw std::runtime_error("Could not seek the layout file.");
    std::string data;
    char buffer[8192];
    DWORD count = 0;
    do {
        if (!ReadFile(file, buffer, sizeof(buffer), &count, nullptr))
            throw std::runtime_error("Could not read the layout file.");
        data.append(buffer, count);
    } while (count);
    return data;
}

bool sameFile(HANDLE a, HANDLE b) {
    BY_HANDLE_FILE_INFORMATION first{}, second{};
    if (!GetFileInformationByHandle(a, &first) || !GetFileInformationByHandle(b, &second))
        throw std::runtime_error("Could not check the layout file identity.");
    return first.dwVolumeSerialNumber == second.dwVolumeSerialNumber &&
           first.nFileIndexHigh == second.nFileIndexHigh &&
           first.nFileIndexLow == second.nFileIndexLow;
}

std::string windowsError(const char *operation) {
    return std::string(operation) + " (Windows error " + std::to_string(GetLastError()) + ").";
}
} // namespace

SaveResult saveLayout(const fs::path &file, const std::string &expected,
                      const std::string &replacement) {
    try {
        Handle original;
        // Deny ordinary concurrent writers while allowing ReplaceFile to replace
        // the path. Keep the handle open until the atomic replacement finishes.
        original.value =
            CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (original.value == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)
                return {SaveStatus::changed, {}};
            return {SaveStatus::failed, windowsError("Could not open layout file")};
        }
        if (read(original.value) != expected)
            return {SaveStatus::changed, {}};
        static std::atomic<unsigned long> sequence{0};
        Temporary temp;
        Handle output;
        for (int i = 0; i < 100; ++i) {
            auto candidate = file.parent_path() /
                             (L".retro-canvas-save-" + std::to_wstring(GetCurrentProcessId()) +
                              L"-" + std::to_wstring(++sequence) + L".tmp");
            output.value = CreateFileW(candidate.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                       FILE_ATTRIBUTE_NORMAL, nullptr);
            if (output.value != INVALID_HANDLE_VALUE) {
                temp.file = std::move(candidate);
                break;
            }
            if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS)
                return {SaveStatus::failed, windowsError("Could not create temporary file")};
        }
        if (temp.file.empty())
            return {SaveStatus::failed, "Could not create temporary file."};
        size_t offset = 0;
        while (offset < replacement.size()) {
            DWORD chunk = static_cast<DWORD>(
                      std::min<size_t>(replacement.size() - offset, 1024 * 1024)),
                  written = 0;
            if (!WriteFile(output.value, replacement.data() + offset, chunk, &written, nullptr) ||
                !written)
                return {SaveStatus::failed, windowsError("Could not write temporary file")};
            offset += written;
        }
        if (!FlushFileBuffers(output.value))
            return {SaveStatus::failed, windowsError("Could not flush temporary file")};
        if (!CloseHandle(output.value)) {
            output.value = INVALID_HANDLE_VALUE;
            return {SaveStatus::failed, windowsError("Could not close temporary file")};
        }
        output.value = INVALID_HANDLE_VALUE;
        Handle current;
        current.value = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (current.value == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)
                return {SaveStatus::changed, {}};
            return {SaveStatus::failed, windowsError("Could not recheck layout file")};
        }
        if (!sameFile(original.value, current.value) || read(current.value) != expected)
            return {SaveStatus::changed, {}};
        if (!ReplaceFileW(file.c_str(), temp.file.c_str(), nullptr, 0, nullptr, nullptr))
            return {SaveStatus::failed, windowsError("Could not replace layout file")};
        temp.file.clear();
        return {SaveStatus::saved, {}};
    } catch (const std::exception &e) {
        return {SaveStatus::failed, e.what()};
    }
}
} // namespace retro_canvas::windows::workshop
