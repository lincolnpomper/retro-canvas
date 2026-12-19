#define NOMINMAX
#include "Runtime/console_capture.hpp"
#include "Runtime/console_integration.hpp"
#include "Runtime/workshop_process.hpp"
#include "Workspace/layout_validation_actions.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace fs = std::filesystem;

static void check(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}

static std::wstring quoteArg(const std::wstring &value) {
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (auto ch : value) {
        if (ch == L'\\') {
            ++slashes;
            continue;
        }
        if (ch == L'\"') {
            result.append(slashes * 2 + 1, L'\\');
            result += ch;
        } else {
            result.append(slashes, L'\\');
            result += ch;
        }
        slashes = 0;
    }
    result.append(slashes * 2, L'\\');
    return result + L'\"';
}

static std::wstring wide(const std::string &value) {
    if (value.empty())
        return {};
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                         static_cast<int>(value.size()), nullptr, 0);
    if (!size)
        throw std::runtime_error("Invalid UTF-8");
    std::wstring result(size, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                             static_cast<int>(value.size()), result.data(), size))
        throw std::runtime_error("Cannot convert UTF-8");
    return result;
}

static int fakeCli(int argc, wchar_t **argv) {
    if (argc < 5 || std::wstring(argv[1]) != L"--workspace" ||
        !fs::equivalent(fs::current_path(), fs::path(argv[2])))
        return 13;
    const std::wstring command = argv[3];
    if (command == L"console-integration") {
        if (argc < 7 || std::wstring(argv[4]) != L"--host" ||
            std::wstring(argv[5]) != L"demo.local")
            return 13;
        const std::wstring action = argv[6];
        if (action == L"--status" && argc == 7) {
            std::cout << "enabled\n";
            return 0;
        }
        if (action == L"--disable" && argc == 7) {
            std::cout << "Integration disabled.\n";
            return 0;
        }
        if (action == L"--enable" && argc == 15 && std::wstring(argv[7]) == L"--renderer" &&
            fs::path(argv[8]) == fs::path(argv[2]) / L"renderer" &&
            std::wstring(argv[9]) == L"--script" &&
            fs::path(argv[10]) == fs::path(argv[2]) / L"launcher.sh" &&
            std::wstring(argv[11]) == L"--stock-launcher" &&
            fs::path(argv[12]) == fs::path(argv[2]) / L"stock" / L"retro-canvas-launch.sh" &&
            std::wstring(argv[13]) == L"--stock-manager" &&
            fs::path(argv[14]) == fs::path(argv[2]) / L"stock" / L"manage-integration.sh") {
            std::cerr << "fixture integration failure";
            return 7;
        }
        return 13;
    }
    if (command == L"validate") {
        if (argc != 6 || std::wstring(argv[4]) != L"gba-demo" || std::wstring(argv[5]) != L"--json")
            return 13;
        std::cout << R"({"ok":false,"layouts":[{"issues":[{"component":"health"}]}]})";
        return 2;
    }
    if (command == L"capture") {
        const fs::path workspace = argv[2];
        const bool console =
            argc == 6 && std::wstring(argv[4]) == L"console" && std::wstring(argv[5]) == L"--json";
        const bool local = argc == 8 && std::wstring(argv[4]) == L"windows" &&
                           std::wstring(argv[5]) == L"--session" &&
                           fs::path(argv[6]) == workspace / L"session-\u00e9" &&
                           std::wstring(argv[7]) == L"--json";
        if (!console && !local)
            return 13;
        if (fs::exists(workspace / L"capture-success")) {
            const auto top = workspace / L"screenshot-top.png",
                       bottom = workspace / L"screenshot-bottom.png";
            std::ofstream(top) << "top";
            std::ofstream(bottom) << "bottom";
            const auto topUtf8 = top.u8string(), bottomUtf8 = bottom.u8string();
            std::cout << nlohmann::json{{"version", 1},
                                        {"event", "capture_complete"},
                                        {"top", std::string(topUtf8.begin(), topUtf8.end())},
                                        {"bottom",
                                         std::string(bottomUtf8.begin(), bottomUtf8.end())}}
                             .dump();
            return 0;
        }
        std::cout << R"({"event":"error","detail":"fixture failure"})";
        return 1;
    }
    if (command == L"workshop") {
        if (argc != 7 || std::wstring(argv[4]) != L"gba-demo" ||
            std::wstring(argv[5]) != L"--scale")
            return 13;
        return std::wstring(argv[6]) == L"2" ? 0 : 7;
    }
    return 13;
}

int wmain(int argc, wchar_t **argv) {
    if (argc > 1)
        return fakeCli(argc, argv);
    const auto workspace =
        fs::temp_directory_path() /
        (L"retro runtime \u00e9 " +
         std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        fs::create_directories(workspace);
        wchar_t executable[32768]{};
        const auto length =
            GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
        check(length > 0 && length < std::size(executable), "Cannot find test executable");
        const LocalizedText text = [](const char *key) {
            const std::string name(key);
            if (name == "windows.validation.outside_canvas")
                return std::wstring(L"Outside: {component}");
            if (name == "windows.capture.failed_detail")
                return std::wstring(L"Capture failed");
            if (name == "windows.capture.cli_unavailable")
                return std::wstring(L"Capture tool unavailable");
            if (name == "windows.capture.error")
                return std::wstring(L"Error: {error}");
            if (name == "windows.capture.saved_prompt")
                return std::wstring(L"Saved: {top}, {bottom}");
            if (name == "windows.capture.local_failed_detail")
                return std::wstring(L"Local capture failed");
            if (name == "windows.capture.local_error")
                return std::wstring(L"Local error: {error}");
            if (name == "windows.capture.local_saved_prompt")
                return std::wstring(L"Local saved: {top}, {bottom}");
            throw std::runtime_error("Unexpected text key");
        };
        const auto report =
            runLayoutValidation(executable, workspace, L"gba-demo", quoteArg, text, wide);
        const ConsoleIntegrationTools tools{executable,
                                            workspace,
                                            workspace / L"renderer",
                                            workspace / L"launcher.sh",
                                            workspace / L"stock/retro-canvas-launch.sh",
                                            workspace / L"stock/manage-integration.sh",
                                            quoteArg};
        const auto integrationStatus = runConsoleIntegration(tools, L"demo.local", L"status");
        check(integrationStatus.exitCode == 0 && (integrationStatus.output == "enabled\n" ||
                                                  integrationStatus.output == "enabled\r\n"),
              "Integration status command differs");
        const auto integrationDisable = runConsoleIntegration(tools, L"demo.local", L"disable");
        check(integrationDisable.exitCode == 0, "Integration disable command differs");
        const auto integrationEnable = runConsoleIntegration(tools, L"demo.local", L"enable");
        check(integrationEnable.exitCode == 7 &&
                  integrationEnable.output == "fixture integration failure",
              "Integration enable command or error differs");
        check(report.state == ValidationResult::issues && report.details == L"\nOutside: health",
              "Validation result or arguments differ");
        check(runLayoutValidation(workspace / L"missing.exe", workspace, L"gba-demo", quoteArg,
                                  text, wide)
                      .state == ValidationResult::unavailable,
              "Missing validator accepted");
        const auto capture = captureConsoleScreens(executable, workspace, quoteArg, text, wide);
        check(capture.folder.empty() && capture.message == L"Error: fixture failure",
              "Capture error or arguments differ");
        const auto localError = captureLocalScreens(
            executable, workspace, workspace / L"session-\u00e9", quoteArg, text, wide);
        check(localError.folder.empty() && localError.message == L"Local error: fixture failure",
              "Local capture error or arguments differ");
        std::ofstream(workspace / L"capture-success") << "1";
        const auto success = captureConsoleScreens(executable, workspace, quoteArg, text, wide);
        check(success.folder == workspace &&
                  success.message == L"Saved: " + (workspace / L"screenshot-top.png").wstring() +
                                         L", " + (workspace / L"screenshot-bottom.png").wstring(),
              "Capture result paths differ");
        const auto localSuccess = captureLocalScreens(
            executable, workspace, workspace / L"session-\u00e9", quoteArg, text, wide);
        check(localSuccess.folder == workspace &&
                  localSuccess.top == workspace / L"screenshot-top.png" &&
                  localSuccess.bottom == workspace / L"screenshot-bottom.png" &&
                  localSuccess.message ==
                      L"Local saved: " + (workspace / L"screenshot-top.png").wstring() + L", " +
                          (workspace / L"screenshot-bottom.png").wstring(),
              "Local capture result paths differ");
        const auto missingCapture =
            captureConsoleScreens(workspace / L"missing.exe", workspace, quoteArg, text, wide);
        check(missingCapture.folder.empty() &&
                  missingCapture.message == L"Capture tool unavailable",
              "Missing console capture CLI not reported");
        const auto missingLocalCapture =
            captureLocalScreens(workspace / L"missing.exe", workspace,
                                workspace / L"session-\u00e9", quoteArg, text, wide);
        check(missingLocalCapture.folder.empty() &&
                  missingLocalCapture.message == L"Capture tool unavailable",
              "Missing local capture CLI not reported");
        for (int scale : {2, 3}) {
            const auto process = startWorkshopProcess(executable, workspace, L"gba-demo", scale);
            check(process.process && process.monitor,
                  "Workshop did not start or cannot be monitored");
            const auto code = waitForWorkshopProcess(process.monitor);
            CloseHandle(process.process);
            check(code == (scale == 2 ? 0u : 7u), "Workshop exit code or arguments differ");
        }
        check(!startWorkshopProcess(workspace / L"missing.exe", workspace, L"gba-demo", 2).process,
              "Missing Workshop CLI accepted");
        fs::remove_all(workspace);
        std::cout << "PASS: validation, console capture and Workshop processes\n";
        return 0;
    } catch (const std::exception &e) {
        std::error_code ignored;
        fs::remove_all(workspace, ignored);
        std::cerr << e.what() << '\n';
        return 1;
    }
}
