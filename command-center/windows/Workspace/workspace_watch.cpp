#define NOMINMAX
#include <windows.h>
#include "workspace_watch.hpp"
#include <algorithm>
#include <chrono>
#include <cwctype>
#include <string>
#include <thread>
#include <vector>

namespace {
std::wstring normalized(std::filesystem::path p) {
    auto value = p.lexically_normal().generic_wstring();
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}

bool overlaps(const std::wstring &path, const std::wstring &relevant) {
    auto prefix = [](const std::wstring &a, const std::wstring &b) {
        return a == b ||
               (b.size() > a.size() && b.compare(0, a.size(), a) == 0 && b[a.size()] == L'/');
    };
    return prefix(path, relevant) || prefix(relevant, path);
}
} // namespace

struct WorkspaceWatch::Impl {
    HANDLE directory = INVALID_HANDLE_VALUE, stop = nullptr, changed = nullptr;
    std::thread worker;
    std::vector<std::wstring> relevant;
    std::function<void(bool)> callback;

    Impl(const std::filesystem::path &root, const std::filesystem::path &game,
         std::function<void(bool)> cb)
        : callback(std::move(cb)) {
        std::error_code ec;
        auto relative = std::filesystem::relative(game, root, ec);
        if (ec || relative.empty() || *relative.begin() == L"..")
            return;
        relevant = {normalized(relative), L"profile/shared", L"profile/index.json", L"sample-data",
                    L"workshop/sample-data"};
        stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        changed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        directory =
            CreateFileW(root.c_str(), FILE_LIST_DIRECTORY,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
        if (!stop || !changed || directory == INVALID_HANDLE_VALUE)
            return;
        worker = std::thread([this] { run(); });
    }

    ~Impl() {
        if (stop)
            SetEvent(stop);
        if (worker.joinable())
            worker.join();
        if (directory != INVALID_HANDLE_VALUE)
            CloseHandle(directory);
        if (changed)
            CloseHandle(changed);
        if (stop)
            CloseHandle(stop);
    }

    void run() {
        alignas(DWORD) char buffer[65536];
        OVERLAPPED ov{};
        ov.hEvent = changed;
        bool pending = false;
        auto deadline = std::chrono::steady_clock::now();
        for (;;) {
            ResetEvent(changed);
            if (!ReadDirectoryChangesW(directory, buffer, sizeof(buffer), TRUE,
                                       FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
                                           FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE,
                                       nullptr, &ov, nullptr)) {
                callback(false);
                return;
            }
            for (;;) {
                DWORD timeout = INFINITE;
                if (pending) {
                    auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                                         deadline - std::chrono::steady_clock::now())
                                         .count();
                    timeout = remaining > 0 ? static_cast<DWORD>(remaining) : 0;
                }
                HANDLE events[] = {stop, changed};
                DWORD state = WaitForMultipleObjects(2, events, FALSE, timeout);
                if (state == WAIT_OBJECT_0) {
                    CancelIoEx(directory, &ov);
                    DWORD ignored;
                    GetOverlappedResult(directory, &ov, &ignored, TRUE);
                    return;
                }
                if (state == WAIT_TIMEOUT) {
                    pending = false;
                    callback(true);
                    continue;
                }
                if (state != WAIT_OBJECT_0 + 1) {
                    CancelIoEx(directory, &ov);
                    DWORD ignored;
                    GetOverlappedResult(directory, &ov, &ignored, TRUE);
                    callback(false);
                    return;
                }
                DWORD bytes = 0;
                if (!GetOverlappedResult(directory, &ov, &bytes, FALSE)) {
                    callback(false);
                    return;
                }
                bool relevantChange = bytes == 0;
                for (DWORD offset = 0; offset < bytes;) {
                    auto info = reinterpret_cast<FILE_NOTIFY_INFORMATION *>(buffer + offset);
                    auto path = normalized(
                        std::wstring(info->FileName, info->FileNameLength / sizeof(wchar_t)));
                    for (auto const &item : relevant)
                        if (overlaps(path, item)) {
                            relevantChange = true;
                            break;
                        }
                    if (!info->NextEntryOffset)
                        break;
                    offset += info->NextEntryOffset;
                }
                if (relevantChange) {
                    pending = true;
                    deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
                }
                break;
            }
        }
    }
};

WorkspaceWatch::WorkspaceWatch(const std::filesystem::path &root,
                               const std::filesystem::path &gameFolder,
                               std::function<void(bool)> callback)
    : impl_(std::make_unique<Impl>(root, gameFolder, std::move(callback))) {}

WorkspaceWatch::~WorkspaceWatch() = default;

bool WorkspaceWatch::available() const {
    return impl_->worker.joinable();
}
