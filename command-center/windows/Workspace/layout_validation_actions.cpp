#define NOMINMAX
#include "layout_validation_actions.hpp"
#include <windows.h>

LayoutValidationReport runLayoutValidation(const std::filesystem::path& cli,
                                           const std::filesystem::path& workspace,
                                           const std::wstring& gameId,
                                           std::wstring (*quoteArg)(const std::wstring&),
                                           const LocalizedText& text,
                                           const std::function<std::wstring(const std::string&)>& wide) {
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE reader = nullptr, writer = nullptr;
    if (!CreatePipe(&reader, &writer, &security, 0)) return {};
    SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
    std::wstring cmd = quoteArg(cli.wstring()) + L" --workspace " + quoteArg(workspace.wstring()) + L" validate " + quoteArg(gameId) + L" --json";
    STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writer; si.hStdError = writer; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    const bool started = CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, workspace.c_str(), &si, &pi) != FALSE;
    CloseHandle(writer);
    LayoutValidationReport result;
    if (started) {
        CloseHandle(pi.hThread);
        std::string output; char buffer[4096]; DWORD count = 0;
        while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count) output.append(buffer, count);
        WaitForSingleObject(pi.hProcess, INFINITE); DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess);
        try {
            result = parseLayoutValidationReport(code, nlohmann::json::parse(output), text, wide);
        } catch (const std::exception& e) {
            OutputDebugStringA(e.what());
            OutputDebugStringA("\n");
        }
    }
    CloseHandle(reader);
    return result;
}
