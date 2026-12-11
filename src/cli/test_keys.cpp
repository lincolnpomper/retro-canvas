#include "test_keys.hpp"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <map>
#include <regex>
#include <stdexcept>
#ifdef __linux__
#include <cerrno>
#include <chrono>
#include <csignal>
#include <fcntl.h>
#include <fstream>
#include <linux/input.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
extern char **environ;
#endif
using companion::Json;

namespace cli {
int test_key_code(const std::string &key) {
    static const std::map<std::string, int> keys = {
        {"start", 28}, {"a", 45},     {"b", 44},     {"x", 31},      {"y", 30}, {"select", 54},
        {"up", 103},   {"down", 108}, {"left", 105}, {"right", 106}, {"l", 16}, {"r", 17}};
    auto it = keys.find(key);
    if (it == keys.end())
        throw std::runtime_error("Unknown test key: " + key);
    return it->second;
}

std::string test_keyboard_event(const std::string &devices) {
    const std::regex event("\\bevent[0-9]+\\b");
    std::vector<std::string> found;
    size_t start = 0;
    while (start < devices.size()) {
        auto end = devices.find("\n\n", start);
        auto block = devices.substr(start, end == std::string::npos ? end : end - start);
        if (block.find("Name=\"InputPlumber Keyboard\"") != std::string::npos) {
            std::smatch match;
            if (!std::regex_search(block, match, event))
                throw std::runtime_error("InputPlumber Keyboard has no event device.");
            found.push_back(match.str());
        }
        if (end == std::string::npos)
            break;
        start = end + 2;
    }
    if (found.size() != 1)
        throw std::runtime_error("Expected exactly one InputPlumber Keyboard.");
    return found.front();
}

bool test_window_focused(const Json &tree, int pid) {
    if (!tree.is_object() || pid <= 0)
        return false;
    std::vector<const Json *> stack{&tree};
    while (!stack.empty()) {
        auto node = stack.back();
        stack.pop_back();
        if (node->contains("pid") && node->at("pid").is_number_integer() &&
            node->at("pid") == pid && node->value("focused", false))
            return true;
        for (const auto *name : {"nodes", "floating_nodes"})
            if (node->contains(name)) {
                if (!node->at(name).is_array())
                    throw std::runtime_error("Invalid Sway window tree.");
                for (const auto &child : node->at(name)) {
                    if (!child.is_object())
                        throw std::runtime_error("Invalid Sway window tree.");
                    stack.push_back(&child);
                }
            }
    }
    return false;
}
#ifdef __linux__
namespace {
volatile std::sig_atomic_t stopped = 0;

void on_signal(int sig) {
    stopped = sig;
}

struct Signals {
    struct sigaction old_int{}, old_term{};

    Signals() {
        struct sigaction action{};
        action.sa_handler = on_signal;
        sigemptyset(&action.sa_mask);
        if (sigaction(SIGINT, &action, &old_int) != 0)
            throw std::runtime_error("Cannot install signal handler.");
        if (sigaction(SIGTERM, &action, &old_term) != 0) {
            sigaction(SIGINT, &old_int, nullptr);
            throw std::runtime_error("Cannot install signal handler.");
        }
        stopped = 0;
    }

    ~Signals() {
        sigaction(SIGINT, &old_int, nullptr);
        sigaction(SIGTERM, &old_term, nullptr);
    }
};

std::string read_file(const std::string &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("Cannot read " + path);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

std::string sway_tree() {
    int pipefd[2];
    if (pipe(pipefd) != 0)
        throw std::runtime_error("Cannot create Sway output pipe.");
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        throw std::runtime_error("Cannot prepare Sway process.");
    }
    int rc = posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
    if (!rc)
        rc = posix_spawn_file_actions_addclose(&actions, pipefd[0]);
    if (!rc)
        rc = posix_spawn_file_actions_addclose(&actions, pipefd[1]);
    char command[] = "swaymsg", option[] = "-t", tree[] = "get_tree";
    char *args[] = {command, option, tree, nullptr};
    pid_t child = 0;
    if (!rc)
        rc = posix_spawnp(&child, command, &actions, nullptr, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(pipefd[1]);
    if (rc) {
        close(pipefd[0]);
        throw std::runtime_error("Cannot start swaymsg.");
    }
    std::string output;
    char buffer[8192];
    bool oversized = false;
    for (;;) {
        auto n = read(pipefd[0], buffer, sizeof(buffer));
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0) {
            close(pipefd[0]);
            waitpid(child, nullptr, 0);
            throw std::runtime_error("Cannot read Sway tree.");
        }
        if (n == 0)
            break;
        output.append(buffer, static_cast<size_t>(n));
        if (output.size() > 8 * 1024 * 1024) {
            oversized = true;
            break;
        }
    }
    close(pipefd[0]);
    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno != EINTR)
            throw std::runtime_error("Cannot wait for swaymsg.");
    }
    if (oversized || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        throw std::runtime_error("Cannot obtain Sway window tree.");
    return output;
}

void event(int fd, unsigned short type, unsigned short code, int value) {
    input_event e{};
    e.type = type;
    e.code = code;
    e.value = value;
    const auto *p = reinterpret_cast<const unsigned char *>(&e);
    size_t remaining = sizeof(e);
    while (remaining) {
        auto n = write(fd, p, remaining);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            throw std::runtime_error("Cannot write test input.");
        p += n;
        remaining -= static_cast<size_t>(n);
    }
}

void send(int fd, int key, int value) {
    event(fd, EV_KEY, static_cast<unsigned short>(key), value);
    event(fd, EV_SYN, SYN_REPORT, 0);
}

struct Device {
    int fd = -1;

    ~Device() {
        if (fd >= 0)
            close(fd);
    }
};
} // namespace

void send_test_keys(int pid, double hold, const std::vector<std::string> &keys) {
    if (pid <= 0 || hold < 0.01 || hold > 3.0 || keys.empty())
        throw std::runtime_error("Invalid PID, hold duration or key list.");
    for (const auto &key : keys)
        (void)test_key_code(key);
    auto name = read_file("/proc/" + std::to_string(pid) + "/comm");
    while (!name.empty() && (name.back() == '\n' || name.back() == '\r'))
        name.pop_back();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (name != "retroarch")
        throw std::runtime_error("Expected a running RetroArch process.");
    auto keyboard = test_keyboard_event(read_file("/proc/bus/input/devices"));
    auto path = "/dev/input/" + keyboard;
    Device device;
    device.fd = open(path.c_str(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    if (device.fd < 0)
        throw std::runtime_error("Cannot open InputPlumber Keyboard.");
    struct stat info{};
    if (fstat(device.fd, &info) != 0 || !S_ISCHR(info.st_mode))
        throw std::runtime_error("Input device is not a character device.");
    Signals signals;
    for (const auto &key : keys) {
        if (stopped)
            throw std::runtime_error("Test input interrupted.");
        if (!test_window_focused(Json::parse(sway_tree()), pid))
            throw std::runtime_error("RetroArch lost focus; refusing input.");
        auto code = test_key_code(key);
        try {
            send(device.fd, code, 1);
            std::this_thread::sleep_for(std::chrono::duration<double>(hold));
        } catch (...) {
            try {
                send(device.fd, code, 0);
            } catch (...) {
            }
            throw;
        }
        send(device.fd, code, 0);
        if (stopped)
            throw std::runtime_error("Test input interrupted.");
        std::cout << key << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
}
#else
void send_test_keys(int, double, const std::vector<std::string> &) {
    throw std::runtime_error("Test input is available only on the Linux console.");
}
#endif
} // namespace cli
