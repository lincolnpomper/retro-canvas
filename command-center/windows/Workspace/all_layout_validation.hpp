#pragma once
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <sstream>
#include <string>

struct AllLayoutValidationResult {
    bool started = false;
    unsigned long exitCode = 1;
    std::string output;
};

inline std::string filterAllLayoutValidationOutput(const std::string &output) {
    std::istringstream input(output);
    std::string line, result;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind("  ALLOWED ", 0) == 0)
            continue;
        result += line + '\n';
    }
    return result;
}

inline AllLayoutValidationResult
runAllLayoutValidation(const std::filesystem::path &cli, const std::filesystem::path &workspace,
                       std::wstring (*quoteArg)(const std::wstring &)) {
    AllLayoutValidationResult result;
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    HANDLE reader = nullptr, writer = nullptr;
    if (!CreatePipe(&reader, &writer, &security, 0))
        return result;
    if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(reader);
        CloseHandle(writer);
        return result;
    }
    auto command =
        quoteArg(cli.wstring()) + L" --workspace " + quoteArg(workspace.wstring()) + L" validate";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writer;
    si.hStdError = writer;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    result.started =
        CreateProcessW(cli.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                       nullptr, workspace.c_str(), &si, &pi) != FALSE;
    CloseHandle(writer);
    if (result.started) {
        CloseHandle(pi.hThread);
        char buffer[4096];
        DWORD count = 0;
        while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count)
            result.output.append(buffer, count);
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &result.exitCode);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(reader);
    return result;
}
