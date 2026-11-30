#include "session_list.hpp"
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <regex>
#include <stdexcept>
#include <charconv>
#include <iterator>
namespace fs = std::filesystem;
static bool plain(const fs::path& path, bool directory) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_REPARSE_POINT) && !!(a & FILE_ATTRIBUTE_DIRECTORY) == directory;
}
static SessionActivity activity(const fs::path& path, bool gameStarting) {

    auto pidPath = path / L"retroarch.pid";
    DWORD attributes = GetFileAttributesW(pidPath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        return SessionActivity::unknown;
    }
    if (!plain(pidPath, false)) return SessionActivity::unknown;
    std::ifstream input(pidPath, std::ios::binary);
    if (!input) return SessionActivity::unknown;
    std::string text((std::istreambuf_iterator<char>(input)), {});
    if (text.size() > 32 || input.bad()) return SessionActivity::unknown;
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' ' || text.back() == '\t')) text.pop_back();
    DWORD pid = 0; auto parsed = std::from_chars(text.data(), text.data() + text.size(), pid);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || pid == 0) return SessionActivity::unknown;
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!process) return GetLastError() == ERROR_INVALID_PARAMETER && !gameStarting ? SessionActivity::inactive : SessionActivity::unknown;
    DWORD state = WaitForSingleObject(process, 0); CloseHandle(process);
    return state == WAIT_TIMEOUT ? SessionActivity::active : state == WAIT_OBJECT_0 && !gameStarting ? SessionActivity::inactive : SessionActivity::unknown;
}
std::vector<SavedSessionInfo> listSavedSessions(const fs::path& root, const std::wstring& game, bool gameStarting) {
    std::vector<SavedSessionInfo> result;
    std::error_code ec;
    if (!fs::exists(root, ec) && !ec) return result;
    if (ec || !fs::is_directory(root, ec)) throw std::runtime_error("Cannot read the sessions directory.");
    const std::wregex pattern(L"session-[0-9]{8}-[0-9]{6}-[0-9]{6}-[a-z0-9_]{8}");
    for (const auto& entry : fs::directory_iterator(root)) {
        auto path = entry.path();
        if (!std::regex_match(path.filename().wstring(), pattern) || !plain(path, true) || !plain(path / L"profile-id.txt", false)) continue;
        std::ifstream file(path / L"profile-id.txt", std::ios::binary);
        std::string id((std::istreambuf_iterator<char>(file)), {});
        while (!id.empty() && (id.back() == '\r' || id.back() == '\n' || id.back() == ' ' || id.back() == '\t')) id.pop_back();
        if (!file || std::wstring(id.begin(), id.end()) != game) continue;
        HANDLE handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE) continue;
        BY_HANDLE_FILE_INFORMATION info{};
        bool ok = GetFileInformationByHandle(handle, &info) && !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
        CloseHandle(handle);
        if (!ok) continue;
        uint64_t index = (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
        result.push_back({path, plain(path / (game + L".srm"), false), activity(path, gameStarting), info.dwVolumeSerialNumber, index});
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.path.filename() > b.path.filename(); });
    return result;
}
