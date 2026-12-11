#define NOMINMAX
#include "../localized_error.hpp"
#include "game_session_actions.hpp"
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

GameSessionProcess startGameSession(const GameSessionOptions &options,
                                    std::wstring (*quoteArg)(const std::wstring &)) {
    std::vector<std::wstring> args = {L"--workspace",
                                      options.workspace.wstring(),
                                      L"game",
                                      L"windows",
                                      options.rom.wstring(),
                                      L"--expected",
                                      options.gameId,
                                      L"--retroarch",
                                      options.retroarch.wstring(),
                                      L"--cores",
                                      options.cores.wstring(),
                                      L"--sessions",
                                      options.sessions.wstring(),
                                      L"--game-scale",
                                      std::to_wstring(options.scale),
                                      L"--experimental",
                                      L"--events-json"};
    if (options.save) {
        args.push_back(L"--save");
        args.push_back(options.save->wstring());
    }
    std::wstring command = quoteArg(options.cli.wstring());
    for (const auto &arg : args)
        command += L" " + quoteArg(arg);
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    HANDLE reader = nullptr, writer = nullptr;
    if (!CreatePipe(&reader, &writer, &security, 0))
        throw LocalizedError("windows.errors.cannot_create_session_output_pipe");
    if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(reader);
        CloseHandle(writer);
        throw LocalizedError("windows.errors.cannot_configure_session_output_pipe");
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writer;
    si.hStdError = writer;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    const bool started =
        CreateProcessW(options.cli.c_str(), command.data(), nullptr, nullptr, TRUE,
                       CREATE_NO_WINDOW, nullptr, options.workspace.c_str(), &si, &pi) != FALSE;
    CloseHandle(writer);
    if (!started) {
        CloseHandle(reader);
        throw LocalizedError("windows.errors.could_not_start_the_game_test");
    }
    CloseHandle(pi.hThread);
    HANDLE monitor = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), pi.hProcess, GetCurrentProcess(), &monitor,
                         SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0)) {
        CloseHandle(reader);
        return {pi.hProcess, nullptr, nullptr};
    }
    return {pi.hProcess, reader, monitor};
}

void monitorGameSession(HANDLE reader, HANDLE monitor,
                        const std::function<void(const std::filesystem::path &)> &onStarted,
                        const std::function<void(DWORD, bool, const std::string &)> &onFinished) {
    std::string pending, detail;
    bool startedEvent = false;
    char chunk[2048];
    DWORD count = 0;
    auto processLine = [&](const std::string &line) {
        try {
            auto event = nlohmann::json::parse(line);
            if (!event.is_object() || event.value("version", 0) != 1)
                return;
            auto kind = event.value("event", std::string());
            if (kind == "session_started") {
                std::filesystem::path path;
                if (event.contains("path") && event["path"].is_string())
                    path = std::filesystem::u8path(event["path"].get<std::string>());
                if (!path.empty() && !path.is_absolute())
                    path.clear();
                startedEvent = true;
                onStarted(path);
            } else if (kind == "error" && event.contains("detail") && event["detail"].is_string())
                detail = event["detail"].get<std::string>();
        } catch (const nlohmann::json::exception &) {
        } catch (const std::exception &error) {
            OutputDebugStringA(error.what());
            OutputDebugStringA("\n");
        }
    };
    while (ReadFile(reader, chunk, sizeof(chunk), &count, nullptr) && count) {
        pending.append(chunk, count);
        size_t end;
        while ((end = pending.find('\n')) != std::string::npos) {
            processLine(pending.substr(0, end));
            pending.erase(0, end + 1);
        }
        if (pending.size() > 65536)
            pending.clear();
    }
    if (!pending.empty())
        processLine(pending);
    CloseHandle(reader);
    WaitForSingleObject(monitor, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(monitor, &code);
    CloseHandle(monitor);
    onFinished(code, startedEvent, detail);
}
