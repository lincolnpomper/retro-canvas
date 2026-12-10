#define NOMINMAX
#include "game_files_dialog.hpp"
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <iterator>

namespace fs = std::filesystem;

void showGameFilesDialog(const Game &game, const LocalizedText &text) {
    const auto folder = text("windows.open_files.folder"),
               layout = text("windows.open_files.layout"),
               components = text("windows.open_files.components"),
               sample = text("windows.open_files.sample");
    const auto title = text("windows.app_title"), instruction = text("windows.main.open_files");
    const TASKDIALOG_BUTTON choices[] = {{100, folder.c_str()},
                                         {101, layout.c_str()},
                                         {102, components.c_str()},
                                         {103, sample.c_str()}};
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    config.hwndParent = GetActiveWindow();
    config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
    config.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    config.pszWindowTitle = title.c_str();
    config.pszMainInstruction = instruction.c_str();
    config.pszContent = game.title.c_str();
    config.cButtons = static_cast<UINT>(std::size(choices));
    config.pButtons = choices;
    int choice = 0;
    if (FAILED(TaskDialogIndirect(&config, &choice, nullptr, nullptr)))
        return;
    fs::path target;
    switch (choice) {
    case 100:
        target = game.layout.parent_path();
        break;
    case 101:
        target = game.layout;
        break;
    case 102:
        target = game.layout.parent_path() / L"components.json";
        break;
    case 103:
        target = game.sample;
        break;
    default:
        return;
    }
    if (target.empty() ||
        reinterpret_cast<INT_PTR>(ShellExecuteW(config.hwndParent, L"open", target.c_str(), nullptr,
                                                nullptr, SW_SHOWNORMAL)) <= 32)
        MessageBoxW(config.hwndParent, text("windows.open_files.failed").c_str(),
                    text("windows.app_name").c_str(), MB_OK | MB_ICONERROR);
}
