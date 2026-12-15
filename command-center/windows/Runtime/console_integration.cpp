#define NOMINMAX
#include "console_integration.hpp"
#include <windows.h>
#include <mutex>
#include <stdexcept>

namespace {
std::mutex integrationOperationMutex;
}

ConsoleIntegrationResult runConsoleIntegration(const ConsoleIntegrationTools &tools,
                                               const std::wstring &host,
                                               const std::wstring &action) {
    if (action != L"status" && action != L"enable" && action != L"disable")
        throw std::invalid_argument("Invalid console integration action.");
    std::unique_lock operationLock(integrationOperationMutex, std::defer_lock);
    if (action != L"status" && !operationLock.try_lock())
        throw std::runtime_error("Another console integration operation is already in progress.");
    auto command = tools.quoteArg(tools.cli.wstring()) + L" --workspace " +
                   tools.quoteArg(tools.workspace.wstring()) + L" console-integration --host " +
                   tools.quoteArg(host) + L" --" + action;
    if (action == L"enable") {
        command += L" --renderer " + tools.quoteArg(tools.renderer.wstring()) + L" --script " +
                   tools.quoteArg(tools.script.wstring());
        command +=
            L" --stock-launcher " +
            tools.quoteArg(
                (tools.script.parent_path() / L"stock-retro-canvas-launch.sh").wstring()) +
            L" --stock-manager " +
            tools.quoteArg((tools.script.parent_path() / L"stock-manage-integration.sh").wstring());
    }

    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    HANDLE reader = nullptr, writer = nullptr;
    if (!CreatePipe(&reader, &writer, &security, 0))
        throw std::runtime_error("Cannot create console integration output pipe.");
    if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(reader);
        CloseHandle(writer);
        throw std::runtime_error("Cannot configure console integration output pipe.");
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = writer;
    startup.hStdError = writer;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    const bool started =
        CreateProcessW(tools.cli.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                       nullptr, tools.workspace.c_str(), &startup, &process) != FALSE;
    CloseHandle(writer);
    if (!started) {
        CloseHandle(reader);
        throw std::runtime_error("Cannot start console integration command.");
    }
    CloseHandle(process.hThread);
    std::string output;
    char buffer[4096];
    DWORD count = 0;
    while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count) {
        if (output.size() < 65536)
            output.append(buffer, count);
    }
    CloseHandle(reader);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;
    const bool gotCode = GetExitCodeProcess(process.hProcess, &code) != FALSE;
    CloseHandle(process.hProcess);
    if (!gotCode)
        throw std::runtime_error("Cannot read console integration command result.");
    return {code, output};
}
