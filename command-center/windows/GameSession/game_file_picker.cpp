#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include "game_file_picker.hpp"
#include <iterator>

std::optional<std::filesystem::path> chooseGameFile(GameFileKind kind, const LocalizedText &text) {
    wchar_t filename[32768]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetActiveWindow();
    const bool rom = kind == GameFileKind::rom;
    const auto filter = text(rom ? "windows.file_filter.rom" : "windows.file_filter.save") + L'\0' +
                        (rom ? L"*.gba;*.sfc;*.smc" : L"*.srm;*.sav") + L'\0' +
                        text("windows.file_filter.all") + L'\0' + L"*.*" + L'\0';
    const auto title = text(rom ? "windows.file_picker.rom" : "windows.file_picker.save");
    dialog.lpstrFilter = filter.c_str();
    dialog.lpstrFile = filename;
    dialog.nMaxFile = static_cast<DWORD>(std::size(filename));
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    dialog.lpstrTitle = title.c_str();
    if (!GetOpenFileNameW(&dialog))
        return std::nullopt;
    return std::filesystem::path(filename);
}
