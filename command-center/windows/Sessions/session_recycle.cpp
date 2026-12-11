#include "../localized_error.hpp"
#include "session_recycle.hpp"
#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <stdexcept>
#include <algorithm>
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;

static void verify(const fs::path &root, const std::wstring &game, const SavedSessionInfo &item,
                   bool running) {
    if (running)
        throw LocalizedError("windows.errors.close_the_game_test_before_moving_sessions");
    auto current = listSavedSessions(root, game, false);
    auto found = std::find_if(current.begin(), current.end(),
                              [&](const auto &entry) { return entry.path == item.path; });
    if (found == current.end() || found->volume != item.volume ||
        found->fileIndex != item.fileIndex)
        throw LocalizedError("windows.errors.a_selected_session_changed_or_no_longer_belongs_to_"
                             "this_game_refresh_a");
    if (found->activity != SessionActivity::inactive)
        throw LocalizedError(
            "windows.errors.a_selected_session_is_running_or_its_activity_cannot_be_determined");
}

void recycleSessions(const fs::path &root, const std::wstring &game,
                     const std::vector<SavedSessionInfo> &selected,
                     const std::function<bool()> &gameRunning,
                     const std::function<void(const fs::path &)> &moveToBin,
                     const std::string &completedAction) {
    if (selected.empty())
        throw LocalizedError("windows.errors.select_at_least_one_session");
    for (const auto &item : selected)
        verify(root, game, item, gameRunning());
    size_t moved = 0;
    try {
        for (const auto &item : selected) {
            verify(root, game, item, gameRunning());
            moveToBin(item.path);
            ++moved;
        }
    } catch (const std::exception &e) {
        const auto key =
            completedAction == "deleted" ? "windows.errors.sessions_deleted_before_failure"
            : completedAction == "moved" ? "windows.errors.sessions_moved_before_failure"
                                         : "windows.errors.sessions_action_before_failure";
        throw LocalizedError(
            key,
            {{"count", std::to_string(moved)}, {"action", completedAction}, {"error", e.what()}},
            std::current_exception());
    }
}

void deleteSessionPermanently(const fs::path &path) {
    ComPtr<IFileOperation> operation;
    if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&operation))))
        throw LocalizedError("windows.errors.cannot_initialize_permanent_deletion");
    // The application has already asked for explicit permanent-deletion confirmation.
    if (FAILED(
            operation->SetOperationFlags(FOF_NOCONFIRMATION | FOF_NOERRORUI | FOFX_EARLYFAILURE)))
        throw LocalizedError("windows.errors.cannot_configure_permanent_deletion");
    ComPtr<IShellItem> item;
    if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))) ||
        FAILED(operation->DeleteItem(item.Get(), nullptr)) ||
        FAILED(operation->PerformOperations()))
        throw LocalizedError("windows.errors.windows_could_not_permanently_delete_the_session");
    BOOL aborted = FALSE;
    if (FAILED(operation->GetAnyOperationsAborted(&aborted)) || aborted || fs::exists(path))
        throw LocalizedError("windows.errors.permanent_deletion_was_cancelled_or_failed");
}

void moveSessionToRecycleBin(const fs::path &path) {
    ComPtr<IFileOperation> operation;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&operation));
    if (FAILED(hr))
        throw LocalizedError("windows.errors.cannot_initialize_the_recycle_bin_operation");
    // Windows warns and asks for confirmation if the item cannot be recycled.
    hr = operation->SetOperationFlags(FOFX_RECYCLEONDELETE | FOFX_ADDUNDORECORD |
                                      FOF_WANTNUKEWARNING);
    if (FAILED(hr))
        throw LocalizedError("windows.errors.cannot_configure_the_recycle_bin_operation");
    ComPtr<IShellItem> item;
    hr = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item));
    if (FAILED(hr) || FAILED(operation->DeleteItem(item.Get(), nullptr)) ||
        FAILED(operation->PerformOperations()))
        throw LocalizedError(
            "windows.errors.windows_could_not_move_the_session_to_the_recycle_bin");
    BOOL aborted = FALSE;
    if (FAILED(operation->GetAnyOperationsAborted(&aborted)) || aborted || fs::exists(path))
        throw LocalizedError("windows.errors.the_recycle_bin_operation_was_cancelled_or_failed");
}
