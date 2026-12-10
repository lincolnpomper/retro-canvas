#define NOMINMAX
#include <windows.h>
#include "workshop_preview.hpp"
#include <atomic>
#include <fstream>
#include <iterator>

namespace retro_canvas::windows::workshop {
namespace fs = std::filesystem;

namespace {
std::wstring quote(const std::wstring &value) {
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
    return result + L"\"";
}

struct Scratch {
    fs::path path;

    ~Scratch() {
        if (!path.empty()) {
            std::error_code ec;
            fs::remove_all(path, ec);
        }
    }
};

std::string read(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
} // namespace

PreviewResult loadWorkshopPreview(const fs::path &cli, const fs::path &workspace,
                                  const fs::path &layout, const std::wstring &game,
                                  const std::string &draft) {
    try {
        static std::atomic<unsigned long> sequence{0};
        Scratch scratch;
        const auto temp = fs::temp_directory_path();
        for (int i = 0; i < 100; ++i) {
            auto path = temp / (L"retro-canvas-editor-" + std::to_wstring(GetCurrentProcessId()) +
                                L"-" + std::to_wstring(++sequence));
            std::error_code ec;
            if (fs::create_directory(path, ec)) {
                scratch.path = std::move(path);
                break;
            }
        }
        if (scratch.path.empty())
            return {{}, "Could not create a preview workspace."};
        fs::path previewLayout = layout;
        if (!draft.empty()) {
            previewLayout = scratch.path / L"layout.json";
            std::ofstream file(previewLayout, std::ios::binary);
            file.write(draft.data(), static_cast<std::streamsize>(draft.size()));
            file.close();
            if (!file)
                return {{}, "Could not write the temporary layout."};
        }
        SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
        HANDLE out =
            CreateFileW((scratch.path / L"output.json").c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                        &security, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        HANDLE err =
            CreateFileW((scratch.path / L"error.log").c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                        &security, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE || err == INVALID_HANDLE_VALUE) {
            if (out != INVALID_HANDLE_VALUE)
                CloseHandle(out);
            if (err != INVALID_HANDLE_VALUE)
                CloseHandle(err);
            return {{}, "Could not create preview output files."};
        }
        auto command = quote(cli.wstring()) + L" --workspace " + quote(workspace.wstring()) +
                       L" preview " + quote(game) + L" --layout " + quote(previewLayout.wstring()) +
                       L" --json";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = out;
        si.hStdError = err;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        PROCESS_INFORMATION pi{};
        bool started =
            CreateProcessW(cli.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                           nullptr, workspace.c_str(), &si, &pi) != FALSE;
        CloseHandle(out);
        CloseHandle(err);
        if (!started)
            return {{}, "Could not start the preview command."};
        CloseHandle(pi.hThread);
        DWORD wait = WaitForSingleObject(pi.hProcess, 30000), code = 1;
        if (wait != WAIT_OBJECT_0) {
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, INFINITE);
        }
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        if (wait != WAIT_OBJECT_0)
            return {{}, "Preview timed out."};
        if (code != 0) {
            auto error = read(scratch.path / L"error.log");
            if (error.size() > 4096)
                error.resize(4096);
            return {{}, error.empty() ? "Preview command failed." : error};
        }
        auto output = read(scratch.path / L"output.json");
        if (output.size() > 16 * 1024 * 1024)
            return {{}, "Preview output is too large."};
        auto document = nlohmann::json::parse(output);
        return {renderPreviewBitmap(document), {}, std::move(document)};
    } catch (const std::exception &e) {
        return {{}, e.what()};
    }
}
} // namespace retro_canvas::windows::workshop
