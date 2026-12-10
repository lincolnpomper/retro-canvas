#include "session_windows.hpp"
#include "windows_session_profile.hpp"
#include "rom.hpp"
#include "sessions.hpp"
#include "sha1.hpp"
#include "sha256.hpp"
#include "layout.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#endif
namespace fs = std::filesystem;

namespace cli {
#ifdef _WIN32
namespace {
struct Handle {
    HANDLE h = nullptr;

    explicit Handle(HANDLE value = nullptr) : h(value) {}

    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }

    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;
};

std::wstring quote(const std::wstring &s) {
    std::wstring out = L"\"";
    size_t slashes = 0;
    for (auto c : s) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        if (c == L'\"') {
            out.append(slashes * 2 + 1, L'\\');
            out += c;
        } else {
            out.append(slashes, L'\\');
            out += c;
        }
        slashes = 0;
    }
    out.append(slashes * 2, L'\\');
    return out + L'\"';
}

std::string configPath(const fs::path &path) {
    auto value = path.generic_u8string();
    std::string result(value.begin(), value.end());
    if (result.find_first_of("\"\r\n") != std::string::npos)
        throw std::runtime_error("Session path contains unsupported characters.");
    return result;
}

void write(const fs::path &path, const std::string &content) {
    std::ofstream out(path, std::ios::binary);
    out << content;
    if (!out)
        throw std::runtime_error("Could not write session file.");
}

bool supportsLoopback(const fs::path &executable) {
    if (fs::file_size(executable) > 256 * 1024 * 1024)
        return false;
    std::ifstream in(executable, std::ios::binary);
    if (!in)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    return bytes.find("network_cmd_bind_address") != std::string::npos;
}

bool waitForLoopback(HANDLE process, DWORD pid, int port) {
    for (int attempt = 0; attempt < 250; ++attempt) {
        if (WaitForSingleObject(process, 0) != WAIT_TIMEOUT)
            return false;
        ULONG bytes = 0;
        auto status = GetExtendedUdpTable(nullptr, &bytes, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
        if (status == ERROR_INSUFFICIENT_BUFFER) {
            std::vector<unsigned char> buffer(bytes);
            if (GetExtendedUdpTable(buffer.data(), &bytes, FALSE, AF_INET, UDP_TABLE_OWNER_PID,
                                    0) == NO_ERROR) {
                auto table = reinterpret_cast<MIB_UDPTABLE_OWNER_PID *>(buffer.data());
                for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                    auto const &entry = table->table[i];
                    if (entry.dwOwningPid == pid &&
                        ntohs(static_cast<u_short>(entry.dwLocalPort)) == port) {
                        if (entry.dwLocalAddr != htonl(INADDR_LOOPBACK))
                            throw std::runtime_error("RetroArch did not bind the command port to "
                                                     "localhost; session stopped.");
                        return true;
                    }
                }
            }
        }
        Sleep(100);
    }
    return false;
}

BOOL CALLBACK closeWindow(HWND window, LPARAM parameter) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == static_cast<DWORD>(parameter))
        PostMessageW(window, WM_CLOSE, 0, 0);
    return TRUE;
}

std::string name() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    std::random_device random;
    static constexpr char alphabet[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    std::ostringstream out;
    out << "session-" << std::setfill('0') << std::setw(4) << t.wYear << std::setw(2) << t.wMonth
        << std::setw(2) << t.wDay << '-' << std::setw(2) << t.wHour << std::setw(2) << t.wMinute
        << std::setw(2) << t.wSecond << '-' << std::setw(6) << t.wMilliseconds * 1000 << '-';
    for (int i = 0; i < 8; ++i)
        out << alphabet[random() % 36];
    return out.str();
}

PROCESS_INFORMATION spawn(HANDLE job, const fs::path &program,
                          const std::vector<std::wstring> &args, const fs::path &log) {
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    Handle output(CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &security, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr));
    if (output.h == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot create process log.");
    std::wstring command = quote(program.wstring());
    for (const auto &arg : args)
        command += L' ' + quote(arg);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = output.h;
    startup.hStdError = output.h;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED,
                        nullptr, program.parent_path().c_str(), &startup, &process))
        throw std::runtime_error("Could not start session process.");
    if (!AssignProcessToJobObject(job, process.hProcess)) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        throw std::runtime_error("Could not isolate session process.");
    }
    if (ResumeThread(process.hThread) == static_cast<DWORD>(-1)) {
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        throw std::runtime_error("Could not resume session process.");
    }
    CloseHandle(process.hThread);
    process.hThread = nullptr;
    return process;
}
} // namespace

int run_windows_session(const fs::path &workspace, const fs::path &tools,
                        const WindowsSessionOptions &o) {
    if (!o.experimental)
        throw std::runtime_error("Windows game testing requires experimental mode.");
    if (o.scale < 1 || o.scale > 6 || o.port < 1 || o.port > 65535)
        throw std::runtime_error("Invalid session scale or port.");
    if (!o.rom.is_absolute() || !o.retroarch.is_absolute() || !o.cores.is_absolute() ||
        !o.sessions.is_absolute() || (!o.save.empty() && !o.save.is_absolute()))
        throw std::runtime_error("Session paths must be absolute.");
    if (!fs::is_regular_file(o.rom) || (!o.save.empty() && !fs::is_regular_file(o.save)))
        throw std::runtime_error("ROM or save file is unavailable.");
    auto id = identify_rom(workspace, o.rom, o.expected);
    if (!id.at("matched").get<bool>() || !id.at("game").at("has_interpreter").get<bool>())
        throw std::runtime_error(
            "ROM does not match the selected game or its interpreter is missing.");
    auto layout = companion::resolve_layout(workspace / "profile", o.expected);
    std::ifstream profileFile(layout.parent_path() / "profile.json");
    auto profile = nlohmann::json::parse(profileFile);
    auto coreName = windows_session_core(profile);
    const std::string extension = o.expected.rfind("snes-", 0) == 0 ? ".sfc" : ".gba";
    auto script = profile.at("interpreter").get<std::string>();
    if (fs::path(script).filename() != script || fs::path(script).extension() != ".lua" ||
        !fs::is_regular_file(layout.parent_path() / script))
        throw std::runtime_error("Game interpreter is missing or invalid.");
    auto core = o.cores / coreName, panel = tools / "retro-canvas.exe";
    if (!fs::is_regular_file(o.retroarch) || !fs::is_regular_file(core) ||
        !fs::is_regular_file(panel))
        throw std::runtime_error("RetroArch, selected core or Retro Canvas panel is missing.");
    if (!supportsLoopback(o.retroarch))
        throw std::runtime_error("This RetroArch build does not support localhost-only command "
                                 "binding. A compatible build is required.");
    Handle lock(CreateMutexW(nullptr, TRUE, L"Local\\RetroCanvasExperimentalWindowsSession"));
    if (!lock.h || GetLastError() == ERROR_ALREADY_EXISTS)
        throw std::runtime_error("Another Windows session is running or could not be checked.");
    if (game_process_running(true))
        throw std::runtime_error(
            "Close running RetroArch and Retro Canvas processes before this test.");
    WSADATA socketData{};
    if (WSAStartup(MAKEWORD(2, 2), &socketData) != 0)
        throw std::runtime_error("Cannot check session port.");
    auto socketHandle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    bool portAvailable = false;
    if (socketHandle != INVALID_SOCKET) {
        BOOL exclusive = TRUE;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        address.sin_port = htons(static_cast<u_short>(o.port));
        portAvailable =
            setsockopt(socketHandle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                       reinterpret_cast<const char *>(&exclusive), sizeof(exclusive)) == 0 &&
            bind(socketHandle, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) == 0;
        closesocket(socketHandle);
    }
    WSACleanup();
    if (!portAvailable)
        throw std::runtime_error("The session command port is unavailable.");
    fs::create_directories(o.sessions);
    fs::path session;
    for (int i = 0; i < 100; ++i) {
        auto candidate = o.sessions / name();
        if (fs::create_directory(candidate)) {
            session = candidate;
            break;
        }
    }
    if (session.empty())
        throw std::runtime_error("Could not create a session directory.");
    try {
        auto romCopy = session / (o.expected + extension),
             saveCopy = session / (o.expected + ".srm");
        fs::copy_file(o.rom, romCopy);
        const auto expectedHash = id.at("sha1").get<std::string>();
        if (sha1_file(romCopy) != expectedHash)
            throw std::runtime_error("ROM changed while copying.");
        std::string saveHash;
        if (!o.save.empty()) {
            saveHash = sha256_file(o.save);
            fs::copy_file(o.save, saveCopy);
            if (sha256_file(saveCopy) != saveHash)
                throw std::runtime_error("Save changed while copying.");
            write(session / "save-source-before.sha256", saveHash + "\n");
        }
        fs::create_directory(session / "captures");
        write(session / "profile-id.txt", o.expected + "\n");
        write(session / "source.txt", "ROM SHA1: " + expectedHash + "\n");
        auto dir = configPath(session), captures = configPath(session / "captures");
        std::ostringstream config;
        config << "network_cmd_enable = \"true\"\nnetwork_cmd_bind_address = "
                  "\"127.0.0.1\"\nnetwork_cmd_port = \""
               << o.port << "\"\nconfig_save_on_exit = \"false\"\n";
        config << "libretro_directory = \"" << configPath(o.cores) << "\"\n";
        const auto info = o.cores.parent_path() / "info";
        if (fs::is_directory(info))
            config << "libretro_info_path = \"" << configPath(info) << "\"\n";
        for (auto key : {"savefile_directory", "savestate_directory", "system_directory"})
            config << key << " = \"" << dir << "\"\n";
        config << "screenshot_directory = \"" << captures << "\"\ncore_options_path = \""
               << configPath(session / "core-options.cfg") << "\"\n"
               << "playlist_directory = \"" << dir << "\"\nhistory_list_enable = \"false\"\n"
               << "rgui_config_directory = \"" << dir << "\"\ninput_remapping_directory = \"" << dir
               << "\"\n"
               << "global_core_options = \"true\"\ngame_specific_options = "
                  "\"false\"\nauto_overrides_enable = \"false\"\nauto_remaps_enable = "
                  "\"false\"\nremap_save_on_exit = \"false\"\n";
        for (auto key :
             {"content_history_path", "content_favorites_path", "content_image_history_path",
              "content_music_history_path", "content_video_history_path"})
            config << key << " = \"" << configPath(session / (std::string(key) + ".lpl")) << "\"\n";
        config << "savefiles_in_content_dir = \"false\"\nsort_savefiles_enable = "
                  "\"false\"\nsort_savefiles_by_content_enable = \"false\"\nsort_savestates_enable "
                  "= \"false\"\nsavestate_auto_save = \"false\"\nsavestate_auto_load = "
                  "\"false\"\nvideo_fullscreen = \"false\"\nvideo_windowed_fullscreen = "
                  "\"false\"\npause_nonactive = \"false\"\n";
        // The SDL panel uses Windows logical pixels; RetroArch scales game pixels
        // directly, so account for the primary display's Windows scaling here.
        SetProcessDPIAware();
        const auto dpi = GetDpiForSystem();
        const double retroScale = o.scale * (dpi ? dpi : 96) / 96.0;
        config << "video_scale = \"" << retroScale
               << "\"\nvideo_window_save_positions = \"false\"\n";
        write(session / "retroarch.cfg", config.str());
        Handle job(CreateJobObjectW(nullptr, nullptr));
        if (!job.h)
            throw std::runtime_error("Could not create session job.");
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &limits,
                                     sizeof(limits)))
            throw std::runtime_error("Could not configure session job.");
        auto retro = spawn(job.h, o.retroarch,
                           {L"-v", L"-c", (session / "retroarch.cfg").wstring(), L"-L",
                            core.wstring(), romCopy.wstring()},
                           session / "retroarch.log");
        Handle retroHandle(retro.hProcess);
        write(session / "retroarch.pid", std::to_string(retro.dwProcessId) + "\n");
        if (!waitForLoopback(retroHandle.h, retro.dwProcessId, o.port))
            throw std::runtime_error("RetroArch did not start a localhost-only command interface.");
        // Load only the selected game's profile; unrelated or misplaced profiles
        // must not prevent this independently verified session from starting.
        auto panelProcess =
            spawn(job.h, panel,
                  {L"--profile-dir", layout.parent_path().wstring(), L"--assets-dir",
                   (workspace / "profile").wstring(), L"--port", std::to_wstring(o.port),
                   L"--initial-profile", std::wstring(o.expected.begin(), o.expected.end()),
                   L"--session-rom", romCopy.wstring(), L"--session-pid",
                   std::to_wstring(retro.dwProcessId), L"--game-scale", std::to_wstring(o.scale),
                   L"--record", (session / "companion.jsonl").wstring(), L"--capture-dir",
                   (session / "captures").wstring()},
                  session / "panel.log");
        Handle panelHandle(panelProcess.hProcess);
        if (o.json_events)
            std::cout << nlohmann::json{{"version", 1},
                                        {"event", "session_started"},
                                        {"path", session.u8string()}}
                             .dump()
                      << std::endl;
        else
            std::cout << "Isolated session: " << session.string() << std::endl;
        HANDLE children[] = {retroHandle.h, panelHandle.h};
        DWORD finished = WaitForMultipleObjects(2, children, FALSE, INFINITE);
        if (finished != WAIT_OBJECT_0 && finished != WAIT_OBJECT_0 + 1)
            throw std::runtime_error("Could not wait for session processes.");
        DWORD code = 1;
        if (!GetExitCodeProcess(children[finished - WAIT_OBJECT_0], &code))
            throw std::runtime_error("Could not inspect session exit status.");
        // Ask the other process to exit cleanly before closing only this job's processes.
        auto other = finished == WAIT_OBJECT_0 ? panelProcess.dwProcessId : retro.dwProcessId;
        auto otherHandle = finished == WAIT_OBJECT_0 ? panelHandle.h : retroHandle.h;
        EnumWindows(closeWindow, static_cast<LPARAM>(other));
        const auto otherWait = WaitForSingleObject(otherHandle, 5000);
        DWORD otherCode = 1;
        const bool otherExitedCleanly = otherWait == WAIT_OBJECT_0 &&
                                        GetExitCodeProcess(otherHandle, &otherCode) &&
                                        otherCode == 0;
        if (!TerminateJobObject(job.h, 0))
            throw std::runtime_error("Could not close session processes.");
        WaitForSingleObject(retroHandle.h, INFINITE);
        WaitForSingleObject(panelHandle.h, INFINITE);
        if (!o.save.empty() && sha256_file(o.save) != saveHash)
            throw std::runtime_error(
                "Original save changed during session; session was preserved.");
        bool connected = false;
        std::ifstream records(session / "companion.jsonl");
        std::string line;
        while (std::getline(records, line))
            try {
                auto sample = nlohmann::json::parse(line);
                if (sample.value("profile", std::string()) == o.expected &&
                    !sample.value("simulated", true))
                    connected = true;
            } catch (...) {
            }
        if (!connected)
            throw std::runtime_error("Session ended without verified game data from RetroArch.");
        if (!otherExitedCleanly)
            throw std::runtime_error(
                "The other session process did not exit cleanly; session was preserved.");
        std::cerr << "Session preserved: " << session.string() << '\n';
        return code == 0 ? 0 : 1;
    } catch (...) {
        std::cerr << "Session preserved: " << session.string() << '\n';
        throw;
    }
}
#else
int run_windows_session(const fs::path &, const fs::path &, const WindowsSessionOptions &) {
    throw std::runtime_error("Windows sessions are only available on Windows.");
}
#endif
} // namespace cli
