#include "Workspace/all_layout_validation.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;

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

int main(int argc, char **argv) {
    if (argc > 1) {
        if (argc != 4 || std::string(argv[1]) != "--workspace" ||
            std::string(argv[3]) != "validate" ||
            !fs::equivalent(fs::current_path(), fs::path(argv[2])))
            return 5;
        if (fs::exists(fs::path(argv[2]) / "invalid")) {
            std::cout << "FAIL game/layout.json\n";
            return 2;
        }
        std::cout << "PASS game/layout.json\n";
        return 0;
    }
    auto workspace = fs::temp_directory_path() /
                     (L"retro canvas validation " + std::to_wstring(GetCurrentProcessId()) + L"-" +
                      std::to_wstring(GetTickCount64()));
    try {
        fs::create_directories(workspace);
        wchar_t executable[32768]{};
        auto length =
            GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
        if (!length || length >= std::size(executable))
            throw std::runtime_error("Cannot locate test executable");
        auto success = runAllLayoutValidation(executable, workspace, quoteArg);
        if (!success.started || success.exitCode != 0 ||
            success.output.find("PASS game/layout.json") == std::string::npos)
            throw std::runtime_error("Successful validation differs");
        if (filterAllLayoutValidationOutput(
                "PASS one\r\n  ALLOWED {detail}\r\nFAIL two\r\n  issue\r\n") !=
            "PASS one\nFAIL two\n  issue\n")
            throw std::runtime_error("Report filtering differs");
        std::ofstream(workspace / "invalid") << "1";
        auto failure = runAllLayoutValidation(executable, workspace, quoteArg);
        if (!failure.started || failure.exitCode != 2 ||
            failure.output.find("FAIL game/layout.json") == std::string::npos)
            throw std::runtime_error("Validation errors not reported");
        if (runAllLayoutValidation(workspace / "missing.exe", workspace, quoteArg).started)
            throw std::runtime_error("Missing CLI was accepted");
        fs::remove_all(workspace);
        return 0;
    } catch (const std::exception &error) {
        std::error_code ignored;
        fs::remove_all(workspace, ignored);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
