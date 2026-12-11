#include "../localized_error.hpp"
#include "session_list.hpp"
#include "sessions.hpp"
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <charconv>
#include <iterator>
namespace fs = std::filesystem;

static bool plain(const fs::path &path, bool directory) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_REPARSE_POINT) &&
           !!(a & FILE_ATTRIBUTE_DIRECTORY) == directory;
}

static SessionActivity activity(const fs::path &path, bool gameStarting) {

    auto pidPath = path / L"retroarch.pid";
    DWORD attributes = GetFileAttributesW(pidPath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        return SessionActivity::unknown;
    }
    if (!plain(pidPath, false))
        return SessionActivity::unknown;
    std::ifstream input(pidPath, std::ios::binary);
    if (!input)
        return SessionActivity::unknown;
    std::string text((std::istreambuf_iterator<char>(input)), {});
    if (text.size() > 32 || input.bad())
        return SessionActivity::unknown;
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' ' ||
                             text.back() == '\t'))
        text.pop_back();
    DWORD pid = 0;
    auto parsed = std::from_chars(text.data(), text.data() + text.size(), pid);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || pid == 0)
        return SessionActivity::unknown;
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!process)
        return GetLastError() == ERROR_INVALID_PARAMETER && !gameStarting
                   ? SessionActivity::inactive
                   : SessionActivity::unknown;
    DWORD state = WaitForSingleObject(process, 0);
    CloseHandle(process);
    return state == WAIT_TIMEOUT                     ? SessionActivity::active
           : state == WAIT_OBJECT_0 && !gameStarting ? SessionActivity::inactive
                                                     : SessionActivity::unknown;
}

std::vector<SavedSessionInfo> listSavedSessions(const fs::path &root, const std::wstring &game,
                                                bool gameStarting) {
    std::vector<SavedSessionInfo> result;
    if (std::any_of(game.begin(), game.end(), [](wchar_t c) { return c > 127; }))
        throw LocalizedError("windows.errors.invalid_game_id");
    std::string gameId;
    gameId.reserve(game.size());
    for (const wchar_t c : game)
        gameId.push_back(static_cast<char>(c));
    for (const auto &entry : cli::sessions_for_game(root, gameId)) {
        const auto &path = entry.path;
        HANDLE handle = CreateFileW(
            path.c_str(), FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            continue;
        BY_HANDLE_FILE_INFORMATION info{};
        bool ok = GetFileInformationByHandle(handle, &info) &&
                  (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                  !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
        CloseHandle(handle);
        if (!ok)
            continue;
        uint64_t index = (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
        result.push_back(
            {path, entry.has_save, activity(path, gameStarting), info.dwVolumeSerialNumber, index});
    }
    std::sort(result.begin(), result.end(),
              [](const auto &a, const auto &b) { return a.path.filename() > b.path.filename(); });
    return result;
}
