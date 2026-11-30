#define NOMINMAX
#include "settings_dialog.hpp"
#include <shobjidl.h>
#include <winrt/base.h>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct Field { const char* key; const wchar_t* label; bool browse; bool folder; };
constexpr Field fields[] = {
    {"workspace", L"Workspace", true, true}, {"layout_projects", L"Layout projects", true, true},
    {"test_sessions", L"Test sessions", true, true}, {"screenshots", L"Screenshots", true, true},
    {"retroarch", L"RetroArch", true, false}, {"retroarch_cores", L"RetroArch cores", true, true},
    {"console_host", L"Console SSH host", false, false}
};
constexpr int editBase = 1000, browseBase = 1100;
struct Context { nlohmann::json initial; const std::function<void(const nlohmann::json&)>* save; };
std::wstring wide(const std::string& value) { return winrt::to_hstring(value).c_str(); }
std::string utf8(const std::wstring& value) { return winrt::to_string(value); }
std::wstring input(HWND dialog, int id) {
    HWND edit = GetDlgItem(dialog, id); int length = GetWindowTextLengthW(edit);
    std::wstring value(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(edit, value.data(), length + 1); value.resize(static_cast<size_t>(length)); return value;
}
void browse(HWND parent, int index) {
    winrt::com_ptr<IFileOpenDialog> picker;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(picker.put())))) return;
    FILEOPENDIALOGOPTIONS options{};
    if (FAILED(picker->GetOptions(&options)) || FAILED(picker->SetOptions(options | FOS_FORCEFILESYSTEM | (fields[index].folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST)))) return;
    std::error_code ec; auto current = std::filesystem::path(input(parent, editBase + index));
    if (!fields[index].folder) current = current.parent_path();
    if (std::filesystem::is_directory(current, ec)) {
        winrt::com_ptr<IShellItem> initial;
        if (SUCCEEDED(SHCreateItemFromParsingName(current.c_str(), nullptr, IID_PPV_ARGS(initial.put())))) picker->SetFolder(initial.get());
    }
    if (FAILED(picker->Show(parent))) return;
    winrt::com_ptr<IShellItem> item; PWSTR path = nullptr;
    if (FAILED(picker->GetResult(item.put())) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) return;
    SetDlgItemTextW(parent, editBase + index, path); CoTaskMemFree(path);
}
INT_PTR CALLBACK handleDialog(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
    auto context = reinterpret_cast<Context*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_INITDIALOG) {
        context = reinterpret_cast<Context*>(lParam); SetWindowLongPtrW(dialog, DWLP_USER, reinterpret_cast<LONG_PTR>(context));
        for (int i = 0; i < static_cast<int>(std::size(fields)); ++i)
            SetDlgItemTextW(dialog, editBase + i, wide(context->initial.at(fields[i].key).get<std::string>()).c_str());
        return TRUE;
    }
    if (message != WM_COMMAND || !context) return FALSE;
    int id = LOWORD(wParam);
    if (id == IDCANCEL) { EndDialog(dialog, IDCANCEL); return TRUE; }
    if (id >= browseBase && id < browseBase + static_cast<int>(std::size(fields))) { browse(dialog, id - browseBase); return TRUE; }
    if (id == IDOK) {
        try {
            auto values = context->initial;
            for (int i = 0; i < static_cast<int>(std::size(fields)); ++i) values[fields[i].key] = utf8(input(dialog, editBase + i));
            (*context->save)(values); EndDialog(dialog, IDOK);
        } catch (const std::exception& e) { auto text = L"Settings were not saved: " + wide(e.what()); MessageBoxW(dialog, text.c_str(), L"Retro Canvas", MB_OK | MB_ICONERROR); }
        return TRUE;
    }
    return FALSE;
}
struct Template {
    std::vector<BYTE> bytes;
    template<class T> void add(const T& value) { const auto* p = reinterpret_cast<const BYTE*>(&value); bytes.insert(bytes.end(), p, p + sizeof(T)); }
    void align() { while (bytes.size() % 4) bytes.push_back(0); }
    void text(const wchar_t* text) { while (*text) add(static_cast<WORD>(*text++)); add(WORD{0}); }
    void control(DWORD style, short x, short y, short width, short height, WORD id, WORD klass, const wchar_t* title) {
        align(); DLGITEMTEMPLATE item{}; item.style = style | WS_CHILD | WS_VISIBLE; item.x = x; item.y = y; item.cx = width; item.cy = height; item.id = id; add(item);
        add(WORD{0xffff}); add(klass); text(title); add(WORD{0});
    }
};
}
bool showSettingsDialog(HWND owner, const nlohmann::json& initial,
                        const std::function<void(const nlohmann::json&)>& save) {
    Template builder; DLGTEMPLATE dialog{}; dialog.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT;
    dialog.cdit = 22; dialog.cx = 380; dialog.cy = 225; builder.add(dialog);
    builder.add(WORD{0}); builder.add(WORD{0}); builder.text(L"Retro Canvas — Settings"); builder.add(WORD{9}); builder.text(L"Segoe UI");
    for (int i = 0; i < static_cast<int>(std::size(fields)); ++i) {
        const short y = static_cast<short>(12 + i * 25);
        builder.control(SS_LEFT, 8, y + 3, 85, 14, static_cast<WORD>(2000 + i), 0x82, fields[i].label);
        builder.control(WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 95, y, 226, 16, static_cast<WORD>(editBase + i), 0x81, L"");
        if (fields[i].browse) builder.control(WS_TABSTOP | BS_PUSHBUTTON, 326, y, 46, 16, static_cast<WORD>(browseBase + i), 0x80, L"Browse...");
    }
    builder.control(WS_TABSTOP | BS_DEFPUSHBUTTON, 267, 201, 50, 16, IDOK, 0x80, L"Save");
    builder.control(WS_TABSTOP | BS_PUSHBUTTON, 322, 201, 50, 16, IDCANCEL, 0x80, L"Cancel");
    Context context{initial, &save};
    auto result = DialogBoxIndirectParamW(GetModuleHandleW(nullptr), reinterpret_cast<const DLGTEMPLATE*>(builder.bytes.data()), owner, handleDialog, reinterpret_cast<LPARAM>(&context));
    if (result == -1) throw std::runtime_error("Could not open the settings dialog.");
    return result == IDOK;
}
