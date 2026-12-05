#define NOMINMAX
#include "console_capture.hpp"
#include <windows.h>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

ConsoleCaptureResult captureConsoleScreens(const fs::path& cli, const fs::path& workspace,
    std::wstring (*quoteArg)(const std::wstring&), const LocalizedText& text,
    const std::function<std::wstring(const std::string&)>& wide) {
    std::string output; DWORD exitCode = 1;
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE}; HANDLE reader = nullptr, writer = nullptr;
    if (CreatePipe(&reader, &writer, &security, 0)) {
        SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
        auto command = quoteArg(cli.wstring()) + L" --workspace " + quoteArg(workspace.wstring()) + L" capture console --json";
        STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = writer; si.hStdError = writer; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        PROCESS_INFORMATION pi{};
        const bool started = CreateProcessW(cli.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, workspace.c_str(), &si, &pi) != FALSE;
        CloseHandle(writer);
        if (started) {
            CloseHandle(pi.hThread); char buffer[4096]; DWORD count = 0;
            while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count) { if (output.size() < 65536) output.append(buffer, count); }
            WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &exitCode); CloseHandle(pi.hProcess);
        }
        CloseHandle(reader);
    }
    ConsoleCaptureResult result{{}, text("windows.capture.failed_detail")};
    try {
        const auto event = nlohmann::json::parse(output);
        if (exitCode == 0 && event.value("version", 0) == 1 && event.value("event", std::string()) == "capture_complete") {
            const auto top = fs::u8path(event.at("top").get<std::string>()), bottom = fs::u8path(event.at("bottom").get<std::string>());
            if (!fs::is_regular_file(top) || !fs::is_regular_file(bottom) || top.parent_path() != bottom.parent_path()) throw LocalizedError("windows.errors.invalid_capture_result");
            result.folder = top.parent_path(); result.message = formatLocalized(text("windows.capture.saved_prompt"), {{L"top", top.wstring()}, {L"bottom", bottom.wstring()}});
        } else if (event.value("event", std::string()) == "error" && event.contains("detail") && event["detail"].is_string()) {
            result.message = formatLocalized(text("windows.capture.error"), {{L"error", wide(event["detail"].get<std::string>())}});
        }
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what()); OutputDebugStringA("\n");
    }
    return result;
}
