#include "capture_console.hpp"
#include <algorithm>
#include <stb/stb_image.h>
#include <array>
#include <cerrno>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>
#if defined(__APPLE__) || defined(__linux__)
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
#if defined(__APPLE__) || defined(__linux__) || defined(_WIN32)
namespace {
constexpr const char *remote = R"REMOTE(set -eu
work=$(mktemp -d /tmp/retro-canvas-screens.XXXXXX)
trap 'rm -rf -- "$work"' EXIT
if [ -S /run/0-runtime-dir/wayland-1 ] && command -v grim >/dev/null 2>&1; then
    export XDG_RUNTIME_DIR=/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1
    grim -s 1 -o DSI-2 "$work/top.png"
    grim -s 1 -o DSI-1 "$work/bottom.png"
elif [ -f /etc/os-release ] && grep -q '^ID=buildroot$' /etc/os-release &&
     command -v kmsgrab >/dev/null 2>&1 && command -v modetest >/dev/null 2>&1 &&
     command -v ffmpeg >/dev/null 2>&1; then
    capture_screen() {
        screen=$1
        name=$2
        connector=$(modetest -c | awk -v screen="$screen" '$3 == "connected" && $4 == screen {print $1}')
        case "$connector" in ''|*[!0-9]*) echo "Cannot identify $screen connector." >&2; return 1;; esac
        kmsgrab --connector "$connector" > "$work/$name.raw" 2> "$work/$name.log" || {
            cat "$work/$name.log" >&2; return 1;
        }
        dimensions=$(sed -n 's/.*size=\([0-9][0-9]*x[0-9][0-9]*\)(\([0-9][0-9]*\)).*/\1 \2/p' "$work/$name.log")
        set -- $dimensions
        [ "$#" -eq 2 ] || { echo "Cannot determine $screen capture dimensions." >&2; return 1; }
        size=$1
        stride=$2
        width=${size%x*}
        height=${size#*x}
        [ "$width" -gt 0 ] && [ "$height" -gt 0 ] && [ "$width" -le 8192 ] &&
            [ "$height" -le 8192 ] && [ "$stride" -eq $((width * 4)) ] &&
            [ "$(wc -c < "$work/$name.raw")" -eq $((stride * height)) ] || {
                echo "Unsupported $screen capture format." >&2; return 1;
            }
        ffmpeg -nostdin -v error -f rawvideo -pixel_format bgra -video_size "$size" \
            -i "$work/$name.raw" -frames:v 1 -pix_fmt rgb24 "$work/$name.png"
    }
    capture_screen DSI-1 top
    capture_screen DSI-2 bottom
else
    echo 'No supported console screen capture method is available.' >&2
    exit 1
fi
tar -C "$work" -cf - top.png bottom.png
)REMOTE";

struct Scratch {
    fs::path path;

    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

std::string unique() {
    static constexpr char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    std::random_device r;
    std::string s;
    for (int i = 0; i < 8; ++i)
        s += chars[r() % 36];
    return s;
}

std::string timestamp() {
    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm t{};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    std::ostringstream out;
    out << std::put_time(&t, "%Y%m%d-%H%M%S");
    return out.str();
}
#ifndef _WIN32
void ssh_capture(const fs::path &ssh, const std::string &host, const fs::path &input,
                 const fs::path &output) {
    std::vector<std::string> args = {
        ssh.string(), "-o", "BatchMode=yes", "-o", "ConnectTimeout=5", host, "sh", "-s"};
    std::vector<char *> argv;
    for (auto &arg : args)
        argv.push_back(arg.data());
    argv.push_back(nullptr);
    int output_fd = open(output.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (output_fd < 0)
        throw std::runtime_error("Cannot create SSH capture file.");
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) {
        close(output_fd);
        throw std::runtime_error("Cannot prepare SSH capture.");
    }
    int rc = posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, input.c_str(), O_RDONLY, 0);
    if (!rc)
        rc = posix_spawn_file_actions_adddup2(&actions, output_fd, STDOUT_FILENO);
    if (!rc)
        rc = posix_spawn_file_actions_addclose(&actions, output_fd);
    if (rc) {
        posix_spawn_file_actions_destroy(&actions);
        close(output_fd);
        throw std::runtime_error("Cannot prepare SSH files.");
    }
    pid_t pid = 0;
    rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(output_fd);
    if (rc)
        throw std::runtime_error("Cannot start SSH: " + std::to_string(rc));
    int status = 0;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            throw std::runtime_error("Cannot wait for SSH.");
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("Console capture over SSH failed.");
}
#else
struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;

    explicit Handle(HANDLE value) : h(value) {}

    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }

    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;
};

std::wstring quote(const std::wstring &value) {
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (auto c : value) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        if (c == L'\"') {
            result.append(slashes * 2 + 1, L'\\');
            result += c;
        } else {
            result.append(slashes, L'\\');
            result += c;
        }
        slashes = 0;
    }
    result.append(slashes * 2, L'\\');
    return result + L'\"';
}

void ssh_capture(const fs::path &ssh, const std::string &host, const fs::path &input,
                 const fs::path &output) {
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    Handle in(CreateFileW(input.c_str(), GENERIC_READ, FILE_SHARE_READ, &security, OPEN_EXISTING,
                          FILE_ATTRIBUTE_NORMAL, nullptr));
    Handle out(CreateFileW(output.c_str(), GENERIC_WRITE, 0, &security, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr));
    Handle err(CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &security, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr));
    if (in.h == INVALID_HANDLE_VALUE || out.h == INVALID_HANDLE_VALUE ||
        err.h == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot prepare SSH capture files.");
    fs::path executable = ssh;
    if (ssh == fs::path("ssh")) {
        wchar_t system[MAX_PATH]{};
        if (!GetSystemDirectoryW(system, MAX_PATH))
            throw std::runtime_error("Cannot locate Windows OpenSSH.");
        executable = fs::path(system) / L"OpenSSH/ssh.exe";
    }
    std::wstring command = quote(executable.wstring()) + L" -o BatchMode=yes -o ConnectTimeout=5 " +
                           quote(fs::u8path(host).wstring()) + L" sh -s";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in.h;
    si.hStdOutput = out.h;
    si.hStdError = err.h;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        throw std::runtime_error(
            "Cannot start Windows OpenSSH. Install the OpenSSH client and check Settings.");
    Handle process(pi.hProcess), thread(pi.hThread);
    if (WaitForSingleObject(process.h, 60000) != WAIT_OBJECT_0) {
        TerminateProcess(process.h, 1);
        WaitForSingleObject(process.h, INFINITE);
        throw std::runtime_error("Console capture over SSH timed out.");
    }
    DWORD code = 1;
    if (!GetExitCodeProcess(process.h, &code) || code != 0)
        throw std::runtime_error("Console capture over SSH failed. Check the host, trusted host "
                                 "key and noninteractive authentication.");
}
#endif
uint64_t octal(const unsigned char *p, size_t n) {
    uint64_t value = 0;
    bool digit = false;
    for (size_t i = 0; i < n && p[i]; ++i) {
        if (p[i] == ' ' && !digit)
            continue;
        if (p[i] < '0' || p[i] > '7' || value > (UINT64_MAX - 7) / 8)
            throw std::runtime_error("Invalid console archive header.");
        digit = true;
        value = value * 8 + (p[i] - '0');
    }
    return value;
}

std::string field(const unsigned char *p, size_t n) {
    size_t len = 0;
    while (len < n && p[len])
        ++len;
    return std::string(reinterpret_cast<const char *>(p), len);
}

void extract_pair(const fs::path &archive, const fs::path &directory) {
    auto size = fs::file_size(archive);
    if (size > 64U * 1024 * 1024)
        throw std::runtime_error("Console capture archive is too large.");
    std::ifstream in(archive, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot read console capture archive.");
    std::array<unsigned char, 512> header{};
    bool top = false, bottom = false;
    while (in.read(reinterpret_cast<char *>(header.data()), header.size())) {
        if (std::all_of(header.begin(), header.end(), [](unsigned char c) { return c == 0; }))
            break;
        uint64_t sum = 0;
        for (size_t i = 0; i < header.size(); ++i)
            sum += (i >= 148 && i < 156) ? ' ' : header[i];
        if (sum != octal(header.data() + 148, 8))
            throw std::runtime_error("Invalid console archive checksum.");
        auto name = field(header.data(), 100);
        auto prefix = field(header.data() + 345, 155);
        if (!prefix.empty() || (name != "top.png" && name != "bottom.png") ||
            (header[156] != 0 && header[156] != '0'))
            throw std::runtime_error("Unexpected file in console capture archive.");
        bool &seen = name == "top.png" ? top : bottom;
        if (seen)
            throw std::runtime_error("Duplicate file in console capture archive.");
        seen = true;
        auto length = octal(header.data() + 124, 12);
        if (length > 32U * 1024 * 1024)
            throw std::runtime_error("Console screenshot is too large.");
        std::vector<char> data(static_cast<size_t>(length));
        if (!in.read(data.data(), static_cast<std::streamsize>(data.size())))
            throw std::runtime_error("Truncated console screenshot.");
        in.ignore(static_cast<std::streamsize>((512 - length % 512) % 512));
        if (!in)
            throw std::runtime_error("Truncated console archive.");
        const unsigned char sig[] = {137, 80, 78, 71, 13, 10, 26, 10};
        auto *b = reinterpret_cast<const unsigned char *>(data.data());
        if (data.size() < 24 || !std::equal(sig, sig + 8, b) ||
            std::string(data.data() + 12, 4) != "IHDR")
            throw std::runtime_error("Invalid console screenshot PNG.");
        auto number = [&](int i) {
            return (uint32_t(b[i]) << 24) | (uint32_t(b[i + 1]) << 16) | (uint32_t(b[i + 2]) << 8) |
                   b[i + 3];
        };
        const auto png_width = number(16), png_height = number(20);
        // Bound decoded memory before calling stb, independently of compressed file size.
        if (!png_width || !png_height || png_width > 8192 || png_height > 8192 ||
            uint64_t(png_width) * png_height > 32U * 1024 * 1024)
            throw std::runtime_error("Invalid or oversized console screenshot dimensions.");
        int width = 0, height = 0, channels = 0;
        auto *pixels =
            stbi_load_from_memory(b, static_cast<int>(data.size()), &width, &height, &channels, 4);
        if (!pixels)
            throw std::runtime_error("Cannot decode console screenshot PNG.");
        stbi_image_free(pixels);
        if (width != static_cast<int>(png_width) || height != static_cast<int>(png_height))
            throw std::runtime_error("Console screenshot dimensions do not match its PNG header.");
        std::ofstream file(directory / name, std::ios::binary);
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!file)
            throw std::runtime_error("Cannot write console screenshot.");
    }
    if (!top || !bottom)
        throw std::runtime_error("Console archive does not contain both screenshots.");
}
} // namespace

void capture_console(const Json &settings, const fs::path &ssh, bool json) {
    auto host = settings.at("console_host").get<std::string>();
    if (host.empty())
        throw std::runtime_error("No console configured. Add a console in Settings or use --host.");
    if (host.front() == '-' ||
        host.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_@.:-") !=
            std::string::npos)
        throw std::runtime_error("Invalid console SSH host.");
    fs::path screenshots = fs::u8path(settings.at("screenshots").get<std::string>());
    fs::create_directories(screenshots);
    Scratch scratch;
    std::string id;
    for (int i = 0; i < 100; ++i) {
        id = unique();
        scratch.path = screenshots / (".screenshot." + id);
        if (fs::create_directory(scratch.path))
            break;
        scratch.path.clear();
    }
    if (scratch.path.empty())
        throw std::runtime_error("Cannot create screenshot workspace.");
    {
        std::ofstream script(scratch.path / "remote.sh", std::ios::binary);
        script << remote;
        if (!script)
            throw std::runtime_error("Cannot prepare console capture.");
    }
    ssh_capture(ssh, host, scratch.path / "remote.sh", scratch.path / "panels.tar");
    extract_pair(scratch.path / "panels.tar", scratch.path);
    auto prefix = "screenshot-" + timestamp() + "-" + id;
    auto top = screenshots / (prefix + "-top.png"), bottom = screenshots / (prefix + "-bottom.png");
    fs::copy_file(scratch.path / "top.png", top);
    try {
        fs::copy_file(scratch.path / "bottom.png", bottom);
    } catch (...) {
        std::error_code ignored;
        fs::remove(top, ignored);
        throw;
    }
    if (json)
        std::cout << Json{{"version", 1},
                          {"event", "capture_complete"},
                          {"top", top.u8string()},
                          {"bottom", bottom.u8string()}}
                         .dump()
                  << '\n';
    else
        std::cout << top.string() << '\n' << bottom.string() << '\n';
}
#else
void capture_console(const Json &, const fs::path &, bool) {
    throw std::runtime_error("Console capture is not yet available on this platform.");
}
#endif
} // namespace cli
