#include "process.hpp"
#include <stdexcept>
#ifdef _WIN32
#include <filesystem>
#include <process.h>
#else
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif
namespace cli {
int run_process(const std::vector<std::string> &arguments) {
    if (arguments.empty() || arguments.front().empty())
        throw std::runtime_error("Missing executable.");
#ifdef _WIN32
    auto quote = [](const std::wstring &value) {
        std::wstring out = L"\"";
        size_t slashes = 0;
        for (wchar_t c : value) {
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
    };
    std::vector<std::wstring> values;
    for (const auto &arg : arguments)
        values.push_back(quote(std::filesystem::u8path(arg).wstring()));
    std::vector<const wchar_t *> argv;
    for (const auto &arg : values)
        argv.push_back(arg.c_str());
    argv.push_back(nullptr);
    auto program = std::filesystem::u8path(arguments.front()).wstring();
    auto result = _wspawnvp(_P_WAIT, program.c_str(), argv.data());
    if (result < 0)
        throw std::runtime_error("Cannot start " + arguments.front());
    return static_cast<int>(result);
#else
    auto values = arguments;
    std::vector<char *> argv;
    for (auto &arg : values)
        argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid = 0;
    auto error = posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);
    if (error)
        throw std::runtime_error("Cannot start " + arguments.front() + ": " +
                                 std::to_string(error));
    int status = 0;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            throw std::runtime_error("Cannot wait for " + arguments.front());
    return WIFEXITED(status) ? WEXITSTATUS(status)
                             : (WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1);
#endif
}
} // namespace cli
