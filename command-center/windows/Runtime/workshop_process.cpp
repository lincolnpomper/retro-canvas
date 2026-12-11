#include "workshop_process.hpp"

WorkshopProcess startWorkshopProcess(const std::filesystem::path &cli,
                                     const std::filesystem::path &workspace,
                                     const std::wstring &gameId, int scale) {
    std::wstring cmd = L"\"" + cli.wstring() + L"\" --workspace \"" + workspace.wstring() +
                       L"\" workshop " + gameId + L" --scale " + std::to_wstring(scale);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(cli.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        workspace.c_str(), &si, &pi))
        return {};
    CloseHandle(pi.hThread);
    WorkshopProcess result{pi.hProcess, nullptr};
    DuplicateHandle(GetCurrentProcess(), result.process, GetCurrentProcess(), &result.monitor,
                    SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0);
    return result;
}

DWORD waitForWorkshopProcess(HANDLE monitor) {
    WaitForSingleObject(monitor, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(monitor, &code);
    CloseHandle(monitor);
    return code;
}
