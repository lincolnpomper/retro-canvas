#include "session_recycle.hpp"
#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <stdexcept>
#include <algorithm>
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
static void verify(const fs::path& root, const std::wstring& game, const SavedSessionInfo& item, bool running) {
    if (running) throw std::runtime_error("Close the game test before moving sessions.");
    auto current = listSavedSessions(root, game, false);
    auto found = std::find_if(current.begin(), current.end(), [&](const auto& entry) { return entry.path == item.path; });
    if (found == current.end() || found->volume != item.volume || found->fileIndex != item.fileIndex)
        throw std::runtime_error("A selected session changed or no longer belongs to this game. Refresh and try again.");
    if (found->activity != SessionActivity::inactive)
        throw std::runtime_error("A selected session is running or its activity cannot be determined.");
}
void recycleSessions(const fs::path& root, const std::wstring& game, const std::vector<SavedSessionInfo>& selected,
                     const std::function<bool()>& gameRunning, const std::function<void(const fs::path&)>& moveToBin,
                     const std::string& completedAction) {
    if (selected.empty()) throw std::runtime_error("Select at least one session.");
    for (const auto& item : selected) verify(root, game, item, gameRunning());
    size_t moved = 0;
    try {
        for (const auto& item : selected) { verify(root, game, item, gameRunning()); moveToBin(item.path); ++moved; }
    } catch (const std::exception& e) {
        throw std::runtime_error(std::to_string(moved) + " session(s) " + completedAction + " before the operation stopped: " + e.what());
    }
}
void deleteSessionPermanently(const fs::path& path) {
    ComPtr<IFileOperation> operation;
    if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&operation))))
        throw std::runtime_error("Cannot initialize permanent deletion.");
    // The application has already asked for explicit permanent-deletion confirmation.
    if (FAILED(operation->SetOperationFlags(FOF_NOCONFIRMATION | FOF_NOERRORUI | FOFX_EARLYFAILURE)))
        throw std::runtime_error("Cannot configure permanent deletion.");
    ComPtr<IShellItem> item;
    if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))) ||
        FAILED(operation->DeleteItem(item.Get(), nullptr)) || FAILED(operation->PerformOperations()))
        throw std::runtime_error("Windows could not permanently delete the session.");
    BOOL aborted = FALSE;
    if (FAILED(operation->GetAnyOperationsAborted(&aborted)) || aborted || fs::exists(path))
        throw std::runtime_error("Permanent deletion was cancelled or failed.");
}
void moveSessionToRecycleBin(const fs::path& path) {
    ComPtr<IFileOperation> operation;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&operation));
    if (FAILED(hr)) throw std::runtime_error("Cannot initialize the Recycle Bin operation.");
    // Windows warns and asks for confirmation if the item cannot be recycled.
    hr = operation->SetOperationFlags(FOFX_RECYCLEONDELETE | FOFX_ADDUNDORECORD | FOF_WANTNUKEWARNING);
    if (FAILED(hr)) throw std::runtime_error("Cannot configure the Recycle Bin operation.");
    ComPtr<IShellItem> item;
    hr = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item));
    if (FAILED(hr) || FAILED(operation->DeleteItem(item.Get(), nullptr)) || FAILED(operation->PerformOperations()))
        throw std::runtime_error("Windows could not move the session to the Recycle Bin.");
    BOOL aborted = FALSE;
    if (FAILED(operation->GetAnyOperationsAborted(&aborted)) || aborted || fs::exists(path))
        throw std::runtime_error("The Recycle Bin operation was cancelled or failed.");
}
